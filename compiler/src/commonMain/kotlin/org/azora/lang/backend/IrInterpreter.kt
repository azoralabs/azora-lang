/*
 * Copyright 2026 AzoraLabs
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package org.azora.lang.backend

import org.azora.lang.frontend.CodePoints
import org.azora.lang.CaseProbe
import org.azora.lang.azRunBlocking
import org.azora.lang.azSync
import org.azora.lang.putIfAbsentCompat
import org.azora.lang.ir.symbolDenotes
import org.azora.lang.ir.IrBinaryOp
import org.azora.lang.ir.IrExpr
import org.azora.lang.ir.IrFunction
import org.azora.lang.ir.IrProgram
import org.azora.lang.ir.IrStmt
import org.azora.lang.ir.IrTopLevel
import org.azora.lang.ir.IrType
import org.azora.lang.ir.mangleMethodSymbol
import org.azora.lang.ir.binaryOperatorSymbol
import org.azora.lang.ir.Intrinsics.NULL_COALESCE
import org.azora.lang.ir.IrUnaryOp
import org.azora.lang.ir.wrapInteger
import kotlin.coroutines.CoroutineContext
import kotlin.coroutines.coroutineContext
import kotlin.math.pow
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import kotlinx.coroutines.delay
import kotlinx.coroutines.channels.SendChannel
import kotlinx.coroutines.channels.produce
import kotlinx.coroutines.async
import kotlinx.coroutines.sync.Mutex

/**
 * Backend - interprets [IrProgram] directly instead of generating code.
 *
 * Uses a scope stack so that `scope { }` blocks introduce new scopes and
 * `::` / `::::` can resolve variables at the correct depth.
 */
/**
 * Debugger attachment point for [IrInterpreter].
 *
 * Debug builds (see `Compiler.compile(debug = true)`) instrument every
 * statement with a `__dbg(line)` call; the interpreter forwards those to
 * [onLine] together with a snapshot of the variables currently in scope.
 * Because the hook is a `suspend` function, a debugger pauses execution by
 * simply not returning until the user resumes.
 */
interface AzoraDebugHost {
    suspend fun onLine(line: Int, locals: Map<String, Any?>)
}

/** The single storage slot every member of a `union` instance shares. */
private const val UNION_SLOT = "__union"

/** 64-bit FNV-1a, the string hash every backend computes. */
private const val FNV_OFFSET = -3750763034362895579L
private const val FNV_PRIME = 1099511628211L

class IrInterpreter {

    /** When set, receives `__dbg` line events from debug-instrumented programs. */
    var debugHost: AzoraDebugHost? = null

    /** When set, receives each println/trace line as it is produced (live output). */
    var outputListener: ((String) -> Unit)? = null

    /**
     * When set, receives exactly the text the program writes, newlines included,
     * as it writes it - and the text is not also captured, so [interpret] returns
     * nothing. A program that runs for a long time, or fails part way, has its
     * output seen as it goes rather than kept until it ends or lost when it fails.
     */
    var outputSink: ((String) -> Unit)? = null

    /**
     * Command-line arguments passed to `func main() { ...args -> … }` (bound to the
     * synthetic variadic `args` param). Set this before [interpret]/[runTests].
     */
    var programArgs: List<String> = emptyList()

    private val output = StringBuilder()
    private val functions = mutableMapOf<String, IrFunction>()
    private val structs = mutableMapOf<String, IrTopLevel.Struct>()

    /**
     * Implementations for extern (`bridge`) functions that the interpreter can run directly.
     * In a real backend these link to native code; here common C-math maps to `kotlin.math`.
     */
    private val externImpls: Map<String, (List<Any?>) -> Any?> = mapOf(
        "sin" to { a -> kotlin.math.sin(a[0] as Double) },
        "cos" to { a -> kotlin.math.cos(a[0] as Double) },
        "tan" to { a -> kotlin.math.tan(a[0] as Double) },
        "asin" to { a -> kotlin.math.asin(a[0] as Double) },
        "acos" to { a -> kotlin.math.acos(a[0] as Double) },
        "atan" to { a -> kotlin.math.atan(a[0] as Double) },
        "sqrt" to { a -> kotlin.math.sqrt(a[0] as Double) },
        "exp" to { a -> kotlin.math.exp(a[0] as Double) },
        "ln" to { a -> kotlin.math.ln(a[0] as Double) },
        "log" to { a -> kotlin.math.log10(a[0] as Double) },
        "floor" to { a -> kotlin.math.floor(a[0] as Double) },
        "ceil" to { a -> kotlin.math.ceil(a[0] as Double) },
        "round" to { a -> kotlin.math.round(a[0] as Double) },
        "abs" to { a -> if (a[0] is Long) kotlin.math.abs(a[0] as Long) else kotlin.math.abs(a[0] as Double) },
        "pow" to { a -> (a[0] as Double).pow(a[1] as Double) },
        // The libm spellings, so a `bridge .C` that names the C function rather
        // than its Azora alias still runs under the interpreter - otherwise a
        // test covering such code can only be run by a native build.
        "fabs" to { a -> kotlin.math.abs(a[0] as Double) },
        "fmod" to { a -> (a[0] as Double).mod(a[1] as Double) },
        "fmin" to { a -> kotlin.math.min(a[0] as Double, a[1] as Double) },
        "fmax" to { a -> kotlin.math.max(a[0] as Double, a[1] as Double) },
        "atan2" to { a -> kotlin.math.atan2(a[0] as Double, a[1] as Double) },
        "hypot" to { a -> kotlin.math.hypot(a[0] as Double, a[1] as Double) },
        "log2" to { a -> kotlin.math.log2(a[0] as Double) },
        "log10" to { a -> kotlin.math.log10(a[0] as Double) },
        "sinh" to { a -> kotlin.math.sinh(a[0] as Double) },
        "cosh" to { a -> kotlin.math.cosh(a[0] as Double) },
        "tanh" to { a -> kotlin.math.tanh(a[0] as Double) },
        "trunc" to { a -> kotlin.math.truncate(a[0] as Double) },
        "cbrt" to { a -> kotlin.math.cbrt(a[0] as Double) },
        "exp2" to { a -> 2.0.pow(a[0] as Double) },
        // `std.time`'s host hooks. A native or WebAssembly build links its own
        // runtime's clocks; without these the interpreter could not tell the time.
        "azoraTimeUnixNanoseconds" to { _ -> unixNanoseconds() },
        "azoraTimeMonotonicNanoseconds" to { _ -> monotonicOrigin.elapsedNow().inWholeNanoseconds },
    )

    /** The reading `azoraTimeMonotonicNanoseconds` counts from; only differences between readings matter. */
    private val monotonicOrigin = kotlin.time.TimeSource.Monotonic.markNow()

    @OptIn(kotlin.time.ExperimentalTime::class)
    private fun unixNanoseconds(): Long {
        val now = kotlin.time.Clock.System.now()
        return now.epochSeconds * 1_000_000_000L + now.nanosecondsOfSecond
    }

    /**
     * The intrinsic behind a `bridge func`, found by name.
     *
     * `scope std` mangles its members (`sqrt` → `__std_math_sqrt`), and the
     * table is keyed by the mathematical name, so a mangled call falls back to
     * its final segment. Nothing outside `externImpls` matches, so an ordinary
     * user function with an underscore in its name is unaffected.
     */
    private fun externImplFor(name: String): ((List<Any?>) -> Any?)? =
        externImpls[name] ?: externImpls[name.substringAfterLast('_').let { if (it == "powr") "pow" else it }]

    /** The runBlocking coroutine scope - used by `task`/`await` for cooperative concurrency. */
    private var coroutineScope: CoroutineScope? = null

    /** Singleton instances for DI (`solo` / `inject`), keyed by type name. Synchronized for parallelism. */
    private val singletons = mutableMapOf<String, Any?>()

    /** Thread-local initializers: name → initializer expression, re-evaluated per coroutine. */
    private val threadLocalInits = mutableListOf<Pair<String, IrExpr>>()

    /** Fire-and-forget tasks created via `launch { … }`; joined before interpret() returns. */
    private val launchedTasks = mutableListOf<kotlinx.coroutines.Deferred<Any?>>()

    /** Reactive storage is owned by the declaration that introduced the `react` scope. */
    private val rememberedValues = mutableMapOf<ReactiveSlotKey, ReactiveCell>()

    /**
     * Whether each conditional effect's condition held last time it was checked.
     *
     * Keyed like a `remember` cell, and for the same reason: the rising edge is
     * owner state, not invocation state. A fresh `RuntimeEffect` is built on
     * every invocation, so an edge recorded there would reset each time and the
     * body would fire whenever the condition merely *was* true.
     */
    private val effectConditionEdges = mutableMapOf<ReactiveSlotKey, Boolean>()
    private val retainedValues = mutableMapOf<ReactiveSlotKey, ReactiveCell>()
    private val preservedValues = mutableMapOf<ReactiveSlotKey, ReactiveCell>()
    private val reactiveInitLocks = mutableMapOf<ReactiveSlotKey, Mutex>()

    /**
     * Per-coroutine execution state. Each coroutine (main + each `task`/`launch`/`flow`)
     * gets its own [ExecState] in its coroutine context, so concurrent tasks on different
     * threads don't share mutable scope/defer/flow state. Accessed via [state].
     */
    private class ExecState(
        var scopes: ArrayDeque<MutableMap<String, Any?>> = ArrayDeque(),
        var deferStack: MutableList<DeferredBlock> = mutableListOf(),
        val yieldAccumulators: ArrayDeque<MutableList<Any?>> = ArrayDeque(),
        val flowProduceChannels: ArrayDeque<SendChannel<Any?>> = ArrayDeque(),
        val threadLocals: MutableMap<String, Any?> = mutableMapOf(),
        val reactiveOwners: ArrayDeque<String> = ArrayDeque(),
        var lazyDependencyCollector: MutableSet<ReactiveCell>? = null,
        var effectDependencyCollector: MutableSet<ReactiveCell>? = null,
        val activeReactiveEffects: ArrayDeque<MutableList<RuntimeEffect>> = ArrayDeque(),
    ) : CoroutineContext.Element {
        companion object Key : CoroutineContext.Key<ExecState>
        override val key: CoroutineContext.Key<*> get() = Key
    }

    /** The current coroutine's execution state. */
    private suspend fun state(): ExecState = coroutineContext[ExecState]!!

    /** A deferred block, optionally restricted to run only on error (`fail defer`). */
    private class DeferredBlock(val body: List<IrStmt>, val onFail: Boolean, val suppress: Boolean = false,
        val scopes: List<MutableMap<String, Any?>> = emptyList())

    /** A local initializer evaluated exactly once, when the binding is first read. */
    private data class ReactiveSlotKey(val owner: String, val name: String)

    /** A versioned cell is the shared storage behind one reactive local binding. */
    private class ReactiveCell(var value: Any?) {
        var version: Long = 0
        val effects = linkedSetOf<RuntimeEffect>()
    }

    /** The local name delegates reads and writes to its owner-backed cell. */
    private class ReactiveBinding(val cell: ReactiveCell)

    private class LazyBinding(val type: IrType, val initializer: IrExpr) {
        var initialized = false
        var evaluating = false
        var value: Any? = null
        var dependencies: Map<ReactiveCell, Long> = emptyMap()
    }

    private class RuntimeEffect(
        val id: Int,
        val body: List<IrStmt>,
        val automatic: Boolean,
        val explicitDependencies: List<String>,
        /** `effect done == true { … }`; null for the dependency forms. */
        val condition: IrExpr? = null,
    ) {
        val dependencies = linkedSetOf<ReactiveCell>()
        var running = false
        /**
         * What the condition said last time, so the body runs on the rising edge.
         *
         * Starts false so an effect whose condition is already true when the
         * owner is entered still fires once - "became true" includes "was true
         * the first time anyone looked".
         */
        var conditionWasTrue = false
    }

    /**
     * Runs the program and returns its captured output (synchronous entry point).
     *
     * Implemented via [azRunBlocking] - a real `runBlocking` on JVM/native (which can block the
     * calling thread), and a stub on Wasm (where blocking is impossible). On Wasm, use
     * [interpretSuspend] instead. The evaluator is `suspend` (to support `await`); it runs on
     * `Dispatchers.Default` so `task`/`launch` achieve real parallelism, and each task gets its
     * own [ExecState] (isolated scopes/defers) so concurrent tasks never share mutable state.
     */
    /**
     * True when this name denotes the intrinsic [local].
     *
     * A builtin reaches the interpreter canonicalized, so the scope it was
     * declared in is part of the symbol. [symbolDenotes] answers the question
     * without naming that scope here.
     *
     * The compiler stands in for a `bridge` or a library declaration, never for
     * a function the program defines: a program's own `contains(xs, x)` or
     * `toString(p)` is called, not replaced by the string builtin of that name.
     */
    private fun String.isIntrinsic(local: String): Boolean =
        symbolDenotes(this, local) && functions[this]?.isLibrary != false

    fun interpret(program: IrProgram): String {
        CaseProbe.current?.interpreting(program, programArgs)
        val mainState = resetFor()
        registerStructs(program)
        return azRunBlocking(Dispatchers.Default + mainState) {
            coroutineScope = this
            runProgramBody(program)
            azSync(output) { output.toString().trimEnd() }
        }
    }

    /**
     * Runs the program as a `suspend` function - the entry point on Wasm, where `runBlocking` is
     * unavailable. Establishes the same `Dispatchers.Default + mainState` context via `withContext`,
     * so `task`/`await`/`flow`/`channel` work cooperatively (single-threaded on Wasm).
     */
    suspend fun interpretSuspend(program: IrProgram): String {
        val mainState = resetFor()
        registerStructs(program)
        return kotlinx.coroutines.withContext(Dispatchers.Default + mainState) {
            coroutineScope = this
            runProgramBody(program)
            azSync(output) { output.toString().trimEnd() }
        }
    }

    /**
     * Runs every `test` block in [program] in isolation - no `main` function
     * required, and a failing assertion in one test does not abort the others.
     * Returns one [TestResult] per `test`, in source order. Used by the
     * `azora test` CLI runner.
     */
    fun runTests(program: IrProgram): List<TestResult> {
        CaseProbe.current?.interpreting(program, programArgs)
        val mainState = resetFor()
        registerStructs(program)
        return azRunBlocking(Dispatchers.Default + mainState) {
            runTestBlocks(program)
        }
    }

    /** Suspend test entry point for Wasm, where blocking a thread is unavailable. */
    suspend fun runTestsSuspend(program: IrProgram): List<TestResult> {
        val mainState = resetFor()
        registerStructs(program)
        return kotlinx.coroutines.withContext(Dispatchers.Default + mainState) {
            runTestBlocks(program)
        }
    }

    private suspend fun kotlinx.coroutines.CoroutineScope.runTestBlocks(program: IrProgram): List<TestResult> {
        coroutineScope = this
        val tests = mutableListOf<IrTopLevel.Test>()
        registerFunctions(program)
        for (item in program.items) {
            when (item) {
                is IrTopLevel.Global -> executeStmt(item.stmt)
                is IrTopLevel.Func -> functions[item.function.name] = item.function
                is IrTopLevel.Test -> tests.add(item)
                is IrTopLevel.Struct, is IrTopLevel.Enum, is IrTopLevel.Extern -> {}
            }
        }
        return tests.map { test ->
            try {
                executeTest(test)
                TestResult(test.name, passed = true, null)
            } catch (e: Exception) {
                TestResult(test.name, passed = false, e.message ?: e.toString())
            }
        }
    }

    /** Clears per-run state and returns a fresh main [ExecState] (with a global scope) to seed the context. */
    private fun resetFor(): ExecState {
        output.clear()
        functions.clear()
        structs.clear()
        launchedTasks.clear()
        rememberedValues.clear()
        retainedValues.clear()
        preservedValues.clear()
        reactiveInitLocks.clear()
        val mainState = ExecState()
        // Global scope
        mainState.scopes.addLast(mutableMapOf("__null" to null))
        return mainState
    }

    private fun registerStructs(program: IrProgram) {
        for (item in program.items) {
            if (item is IrTopLevel.Struct) structs[item.name] = item
        }
    }

    /**
     * Processes top-level items in source order, runs `main`, runs `test` blocks, joins fire-and-forget
     * `launch` tasks, and finally runs lifecycle `hook`s. Must run inside the coroutine context seeded
     * by [interpret] / [interpretSuspend] so [state] resolves the main [ExecState].
     */
    /**
     * Every function is callable before any global initializer runs, wherever
     * it is declared: an initializer may call one declared after it, and the
     * library functions a program uses are placed after the program's own items.
     */
    private fun registerFunctions(program: IrProgram) {
        for (item in program.items) {
            if (item is IrTopLevel.Func) functions[item.function.name] = item.function
        }
    }

    private suspend fun runProgramBody(program: IrProgram) {
        // Collect tests
        val tests = mutableListOf<IrTopLevel.Test>()
        registerFunctions(program)

        // Process top-level items in source order
        for (item in program.items) {
            when (item) {
                is IrTopLevel.Global -> {
                    // Thread-local variables (`__tl_` prefix) go into per-ExecState storage.
                    val name = when (val stmt = item.stmt) {
                        is IrStmt.VarDecl -> stmt.name
                        is IrStmt.FinDecl -> stmt.name
                        is IrStmt.LetDecl -> stmt.name
                        else -> null
                    }
                    if (name != null && name.startsWith("__tl_")) {
                        executeStmt(item.stmt) // evaluates initializer, stores in global scope
                        // Move from global scope to threadLocals so child coroutines get fresh copies.
                        val value = state().scopes.first()[name]
                        state().scopes.first().remove(name)
                        state().threadLocals[name] = value
                        // Store the initializer so child coroutines (task/launch/flow) can re-evaluate it.
                        val init = when (val stmt = item.stmt) {
                            is IrStmt.VarDecl -> stmt.initializer
                            is IrStmt.FinDecl -> stmt.initializer
                            is IrStmt.LetDecl -> stmt.initializer
                            else -> null
                        }
                        if (init != null) threadLocalInits.add(name to init)
                    } else {
                        executeStmt(item.stmt)
                    }
                }
                is IrTopLevel.Func -> functions[item.function.name] = item.function
                is IrTopLevel.Test -> tests.add(item)
                is IrTopLevel.Struct -> { /* struct definitions need no execution */ }
                is IrTopLevel.Enum -> { /* enum metadata needs no execution */ }
                is IrTopLevel.Extern -> { /* extern declarations need no execution */ }
            }
        }

        // Execute main
        val main = functions["main"] ?: error("No 'main' function found")
        // `func main() { ...args -> … }` binds CLI args to a synthetic variadic param.
        val mainArgs = if (main.params.isNotEmpty()) listOf(programArgs.toMutableList()) else emptyList<Any?>()
        executeFunction(main, mainArgs)

        // Execute tests after main
        for (test in tests) {
            executeTest(test)
        }

        // Join any fire-and-forget `launch { … }` tasks so their side effects complete.
        val toJoin = azSync(launchedTasks) { launchedTasks.toList() }
        for (task in toJoin) task.await()
    }

    private suspend fun executeTest(test: IrTopLevel.Test) {
        executeFunction(IrFunction("__test", emptyList(), IrType.Unit, test.body), emptyList())
    }

    // -- Scope management ---------------------------------------------------

    private suspend fun pushScope() { state().scopes.addLast(mutableMapOf()) }
    private suspend fun popScope() { state().scopes.removeLast() }

    private suspend fun defineVar(name: String, value: Any?) {
        state().scopes.last()[name] = value
    }

    private class ExchangeLocation(
        val owner: Any,
        val key: Any,
        val read: () -> Any?,
        val write: (Any?) -> Unit,
    )

    private suspend fun exchangeLocation(place: IrExpr): ExchangeLocation = when (place) {
        is IrExpr.Var -> {
            val st = state()
            val scope = if (place.name.startsWith("__tl_") && place.name in st.threadLocals) st.threadLocals
                else st.scopes.asReversed().firstOrNull { place.name in it }
                    ?: error("undefined exchange location '${place.name}'")
            val value = scope[place.name]
            check(value !is ReactiveBinding && value !is LazyBinding) { "exchange of reactive/lazy storage is not supported" }
            if (value is RefCell) ExchangeLocation(value, "value", { value.value }, { value.value = it })
            else ExchangeLocation(scope, place.name, { scope[place.name] }, { scope[place.name] = it })
        }
        is IrExpr.Member -> {
            @Suppress("UNCHECKED_CAST")
            val owner = evalExpr(place.target) as? MutableMap<String, Any?>
                ?: error("exchange field requires pack storage")
            check(place.name in owner) { "unknown exchange field '${place.name}'" }
            ExchangeLocation(owner, place.name, { owner[place.name] }, { owner[place.name] = it })
        }
        is IrExpr.Index -> {
            @Suppress("UNCHECKED_CAST")
            val owner = evalExpr(place.target) as? MutableList<Any?>
                ?: error("exchange index requires array storage")
            val index = evalExpr(place.index) as Long
            check(index >= 0 && index < owner.size.toLong()) { "exchange array index $index out of bounds for size ${owner.size}" }
            ExchangeLocation(owner, index, { owner[index.toInt()] }, { owner[index.toInt()] = it })
        }
        else -> error("unsupported exchange location")
    }

    private suspend fun assignVar(name: String, value: Any?) {
        // Thread-local variables: store in the per-ExecState map.
        if (name.startsWith("__tl_") && name in state().threadLocals) {
            state().threadLocals[name] = value
            return
        }
        val s = state().scopes
        // Search from innermost to outermost for existing binding
        for (i in s.indices.reversed()) {
            if (name in s[i]) {
                val existing = s[i][name]
                // Auto-deref: if the variable holds a RefCell (ref/out param), update the cell.
                when (existing) {
                    is RefCell -> existing.value = value
                    is ReactiveBinding -> {
                        val effects = azSync(existing.cell) {
                            existing.cell.value = value
                            existing.cell.version++
                            existing.cell.effects.toList()
                        }
                        for (effect in effects) runReactiveEffect(effect)
                    }
                    else -> s[i][name] = value
                }
                return
            }
        }
        s.last()[name] = value
    }

    /** Look up variable from innermost scope outward. */
    /** User-visible variables in scope, innermost shadowing outermost (for the debugger). */
    private suspend fun snapshotLocals(): Map<String, Any?> {
        val snapshot = LinkedHashMap<String, Any?>()
        for (scope in state().scopes) {
            for ((name, value) in scope) {
                if (!name.startsWith("__")) snapshot[name] = value
            }
        }
        return snapshot
    }

    private suspend fun lookupVar(name: String): Any? {
        // Thread-local variables: each ExecState has its own independent copy.
        if (name.startsWith("__tl_") && name in state().threadLocals) return state().threadLocals[name]
        val s = state().scopes
        for (i in s.indices.reversed()) {
            if (name in s[i]) {
                // Auto-deref: if the variable holds a RefCell (ref/out param), return the inner value.
                val value = s[i][name]
                return when (value) {
                    is RefCell -> value.value
                    is ReactiveBinding -> {
                        state().lazyDependencyCollector?.add(value.cell)
                        state().effectDependencyCollector?.add(value.cell)
                        azSync(value.cell) { value.cell.value }
                    }
                    is LazyBinding -> {
                        val stale = value.dependencies.any { (cell, version) ->
                            azSync(cell) { cell.version } != version
                        }
                        if (!value.initialized || stale) {
                            if (value.evaluating) error("cyclic lazy initialization of '$name'")
                            value.evaluating = true
                            val st = state()
                            val parentCollector = st.lazyDependencyCollector
                            val dependencies = linkedSetOf<ReactiveCell>()
                            st.lazyDependencyCollector = dependencies
                            try {
                                value.value = materializeDeclared(value.type, evalExpr(value.initializer))
                                value.dependencies = dependencies.associateWith { cell ->
                                    azSync(cell) { cell.version }
                                }
                                value.initialized = true
                            } finally {
                                st.lazyDependencyCollector = parentCollector
                                value.evaluating = false
                            }
                        }
                        state().lazyDependencyCollector?.addAll(value.dependencies.keys)
                        value.value
                    }
                    else -> value
                }
            }
        }
        return null
    }

    // -- Execution ----------------------------------------------------------

    private suspend fun executeFunction(func: IrFunction, args: List<Any?>): Any? {
        pushScope()
        try {
            // Bind parameters (ref/out params arrive pre-wrapped in RefCells from evalCall).
            for (i in func.params.indices) {
                defineVar(func.params[i].first, args[i])
            }

            val st = state()
            if (func.isReactive) st.reactiveOwners.addLast(func.name)
            if (func.isReactive) st.activeReactiveEffects.addLast(mutableListOf())
            val savedDefers = st.deferStack
            st.deferStack = mutableListOf()
            var retValue: Any? = null
            var failed = false
            var toRethrow: AzoraThrownException? = null
            var suppressed = false
            try {
                val result = executeBody(func.body)
                retValue = (result as? ReturnSignal)?.value
            } catch (e: AzoraThrownException) {
                // The function exited via `throw`/`fail` - fail-defers should run.
                failed = true
                toRethrow = e
            } finally {
                try {
                    // Run deferred blocks in reverse order (LIFO). Skip `fail defer`
                    // blocks when the function returned normally.
                    for (i in st.deferStack.indices.reversed()) {
                        val d = st.deferStack[i]
                        if (d.onFail && !failed) continue
                        val activeScopes = st.scopes
                        st.scopes = ArrayDeque(d.scopes)
                        try { executeBody(d.body) } finally { st.scopes = activeScopes }
                        if (d.suppress) suppressed = true
                    }
                } finally {
                    st.deferStack = savedDefers
                    if (func.isReactive) {
                        val effects = st.activeReactiveEffects.removeLast()
                        for (effect in effects) unsubscribe(effect)
                        st.reactiveOwners.removeLast()
                    }
                }
            }
            if (toRethrow != null && !suppressed) throw toRethrow
            return when (func.returnType) {
                IrType.Unit -> kotlin.Unit
                IrType.Nothing -> error("Nothing-returning function '${func.name}' returned normally")
                else -> retValue
            }
        } finally {
            popScope()
        }
    }

    private suspend fun executeBody(body: List<IrStmt>): Any? {
        for (stmt in body) {
            val result = executeStmt(stmt)
            if (result is ControlSignal) return result
        }
        return null
    }

    private suspend fun executeStmt(stmt: IrStmt): Any? {
        when (stmt) {
            is IrStmt.VarDecl -> executeDeclaration(stmt.name, stmt.type, stmt.initializer, stmt.reactiveLifetime, stmt.lazy)
            is IrStmt.FinDecl -> executeDeclaration(stmt.name, stmt.type, stmt.initializer, stmt.reactiveLifetime, stmt.lazy)
            is IrStmt.LetDecl -> executeDeclaration(stmt.name, stmt.type, stmt.initializer, stmt.reactiveLifetime, stmt.lazy)
            is IrStmt.Assignment -> assignVar(stmt.name, evalExpr(stmt.value))
            is IrStmt.Return -> {
                val value = stmt.value?.let { evalExpr(it) }
                return ReturnSignal(value)
            }
            is IrStmt.ExprStmt -> evalExpr(stmt.expr)
            is IrStmt.If -> {
                val cond = evalExpr(stmt.condition) as Boolean
                val branch = if (cond) stmt.thenBranch else stmt.elseBranch
                if (branch != null) {
                    val result = executeBody(branch)
                    if (result is ControlSignal) return result
                }
            }
            is IrStmt.Scope -> {
                pushScope()
                var signal: ControlSignal? = null
                val result = try { executeBody(stmt.body) } finally { popScope() }
                if (result is ControlSignal) signal = result
                if (signal != null) return signal
            }
            is IrStmt.While -> {
                while (evalExpr(stmt.condition) as Boolean) {
                    pushScope()
                    val result = try { executeBody(stmt.body) } finally { popScope() }
                    when (result) {
                        is ReturnSignal -> return result
                        is BreakSignal -> {
                            // Consume unlabeled break or one aimed at this loop; else propagate.
                            if (result.label == null || result.label == stmt.label) break
                            return result
                        }
                        is ContinueSignal -> {
                            if (result.label != null && result.label != stmt.label) return result
                            // else fall through to the next iteration
                        }
                    }
                }
            }
            is IrStmt.For -> {
                val start = evalExpr(stmt.start) as Long
                val end = evalExpr(stmt.end) as Long
                val step = (stmt.step?.let { evalExpr(it) as Long } ?: 1L)
                check(step > 0) { "range step must be positive" }
                // Int bounds are widened to Long before subtracting, so even
                // an empty range at Int.MIN_VALUE cannot wrap into a valid row.
                var i = if (stmt.descending) start - 1 else start
                var ordinal = 0L
                while (if (stmt.descending) i >= end else if (stmt.inclusive) i <= end else i < end) {
                    pushScope()
                    defineVar(stmt.counter, i)
                    stmt.indexName?.let { defineVar(it, ordinal) }
                    val result = try { executeBody(stmt.body) } finally { popScope() }
                    when (result) {
                        is ReturnSignal -> return result
                        is BreakSignal -> {
                            if (result.label == null || result.label == stmt.label) break
                            return result
                        }
                        is ContinueSignal -> {
                            if (result.label != null && result.label != stmt.label) return result
                        }
                    }
                    ordinal++
                    i = if (stmt.descending) i - step else i + step
                }
            }
            is IrStmt.ForEach -> {
                val iterable = evalExpr(stmt.iterable)
                // Both MutableList and kotlinx ReceiveChannel expose `iterator()`, but neither
                // shares a common Iterable supertype, so iterate each directly.
                when (iterable) {
                    is MutableList<*> -> {
                        for ((ordinal, item) in iterable.withIndex()) {
                            pushScope()
                            defineVar(stmt.elem, item)
                            stmt.indexName?.let { defineVar(it, ordinal.toLong()) }
                            val result = try { executeBody(stmt.body) } finally { popScope() }
                            when (result) {
                                is ReturnSignal -> return result
                                is BreakSignal -> {
                                    if (result.label == null || result.label == stmt.label) break
                                    return result
                                }
                                is ContinueSignal -> if (result.label != null && result.label != stmt.label) return result
                            }
                        }
                    }
                    is kotlinx.coroutines.channels.ReceiveChannel<*> -> {
                        try {
                            var ordinal = 0L
                            for (item in iterable) {
                                pushScope()
                                defineVar(stmt.elem, item)
                                stmt.indexName?.let { defineVar(it, ordinal) }
                                val result = executeBody(stmt.body)
                                popScope()
                                when (result) {
                                    is ReturnSignal -> return result
                                    is BreakSignal -> {
                                        if (result.label == null || result.label == stmt.label) break
                                        return result
                                    }
                                    is ContinueSignal -> if (result.label != null && result.label != stmt.label) return result
                                }
                                ordinal++
                            }
                        } finally {
                            // Cancel the producer so an early `break` (or an infinite flow)
                            // doesn't leave it suspended and block runBlocking.
                            @Suppress("UNCHECKED_CAST")
                            (iterable as kotlinx.coroutines.channels.ReceiveChannel<Any?>).cancel()
                        }
                    }
                    else -> error("cannot iterate over $iterable")
                }
            }
            is IrStmt.Loop -> {
                while (true) {
                    pushScope()
                    val result = try { executeBody(stmt.body) } finally { popScope() }
                    when (result) {
                        is ReturnSignal -> return result
                        is BreakSignal -> {
                            if (result.label == null || result.label == stmt.label) break
                            return result
                        }
                        is ContinueSignal -> {
                            if (result.label != null && result.label != stmt.label) return result
                        }
                    }
                }
            }
            is IrStmt.Break -> return BreakSignal(stmt.label)
            is IrStmt.Continue -> return ContinueSignal(stmt.label)
            is IrStmt.Defer -> { state().deferStack.add(DeferredBlock(stmt.body, stmt.onFail, stmt.suppress, state().scopes.toList())) }
            is IrStmt.Effect -> registerReactiveEffect(stmt)
            is IrStmt.Yield -> {
                val st = state()
                val channel = st.flowProduceChannels.lastOrNull()
                val value = evalExpr(stmt.value)
                if (channel != null) channel.send(value) // lazy flow: suspend until received
                else st.yieldAccumulators.lastOrNull()?.add(value) // eager fallback
            }
            is IrStmt.Exchange -> {
                val left = exchangeLocation(stmt.left)
                val right = exchangeLocation(stmt.right)
                if (left.owner !== right.owner || left.key != right.key) {
                    val a = left.read()
                    val b = right.read()
                    left.write(b)
                    right.write(a)
                }
            }
            is IrStmt.IndexAssign -> {
                val target = evalExpr(stmt.target)
                val key = evalExpr(stmt.index)
                val value = evalExpr(stmt.value)
                when (target) {
                    is MutableMap<*, *> -> {
                        // A pack instance assigns through its `oper[]=` (`Type_indexSet`).
                        val structType = target["__type"] as? String
                        val setFn = structType?.let { functions["${it}_indexSet"] }
                        if (setFn != null) {
                            executeFunction(setFn, listOf(target, key, value))
                        } else {
                            @Suppress("UNCHECKED_CAST")
                            (target as MutableMap<Any?, Any?>)[key] = value
                        }
                    }
                    is MutableList<*> -> {
                        @Suppress("UNCHECKED_CAST")
                        val list = target as MutableList<Any?>
                        val index = slot(key, target.size)
                        val previous = list[index]
                        list[index] = value
                        destroyOwned(previous)
                    }
                    is Pointer -> {
                        target.buffer[target.index + (key as Long).toInt()] = value
                    }
                    else -> error("Cannot index-assign to $target")
                }
            }
            is IrStmt.MemberAssign -> {
                // Auto-deref: assigning through a pointer writes through it (`p.v = x` == `(*p).v = x`).
                var target = evalExpr(stmt.target)
                if (target is Pointer) target = target.value
                @Suppress("UNCHECKED_CAST")
                val map = target as MutableMap<String, Any?>
                map[unionSlotKey(map) ?: stmt.name] = evalExpr(stmt.value)
            }
            is IrStmt.When -> {
                val scrut = evalExpr(stmt.scrutinee)
                var matched = false
                for (b in stmt.branches) {
                    var hit = false
                    for (p in b.patterns) {
                        if (p is IrExpr.SlotPattern) {
                            val scrutMap = scrut as? Map<*, *>
                            if (scrutMap != null && scrutMap["__tag"] == p.variantName) {
                                for (i in p.bindings.indices) {
                                    defineVar(p.bindings[i], scrutMap["__$i"])
                                }
                                hit = true; break
                            }
                        } else if (p is IrExpr.Call && p.name == "__isCheck") {
                            // `is Type` pattern (e.g. matching a Var<…>): a boolean type test on the scrutinee.
                            if (evalExpr(p) == true) { hit = true; break }
                        } else if (evalExpr(p) == scrut) { hit = true; break }
                    }
                    if (hit) {
                        matched = true
                        pushScope()
                        val result = executeBody(b.body)
                        popScope()
                        if (result is ControlSignal) return result
                        break
                    }
                }
                if (!matched && stmt.elseBranch != null) {
                    pushScope()
                    val result = executeBody(stmt.elseBranch)
                    popScope()
                    if (result is ControlSignal) return result
                }
            }
            is IrStmt.Throw -> throw AzoraThrownException(evalExpr(stmt.value))
            is IrStmt.Try -> {
                pushScope()
                var thrown: AzoraThrownException? = null
                var signal: ControlSignal? = null
                try {
                    val result = executeBody(stmt.body)
                    if (result is ControlSignal) signal = result
                } catch (e: AzoraThrownException) {
                    thrown = e
                }
                popScope()
                if (signal != null) return signal
                if (thrown != null && stmt.catchBody != null) {
                    pushScope()
                    if (stmt.catchName != null) defineVar(stmt.catchName, thrown.value)
                    val result = executeBody(stmt.catchBody)
                    popScope()
                    if (result is ControlSignal) return result
                } else if (thrown != null) {
                    throw thrown
                }
            }
            is IrStmt.Assert -> {
                val cond = evalExpr(stmt.condition) as Boolean
                if (!cond) {
                    val msg = formatValue(evalExpr(stmt.message))
                    error("Assertion failed: $msg")
                }
            }
            is IrStmt.Trace -> {
                val level = formatValue(evalExpr(stmt.level)).uppercase()
                val msg = formatValue(evalExpr(stmt.message))
                write("[$level] $msg\n")
                outputListener?.invoke("[$level] $msg")
            }
        }
        return null
    }

    /** Defines an ordinary, lazy, or owner-backed reactive local. */
    private suspend fun executeDeclaration(
        name: String,
        type: IrType,
        initializer: IrExpr,
        lifetime: IrStmt.ReactiveLifetime?,
        lazy: Boolean,
    ) {
        if (lifetime == null) {
            defineVar(
                name,
                if (lazy) LazyBinding(type, initializer)
                else materializeDeclared(type, evalExpr(initializer)),
            )
            return
        }

        val owner = state().reactiveOwners.lastOrNull()
            ?: error("reactive binding '$name' executed outside a react owner")
        val key = ReactiveSlotKey(owner, name)
        val store = when (lifetime) {
            IrStmt.ReactiveLifetime.REMEMBER -> rememberedValues
            IrStmt.ReactiveLifetime.RETAIN -> retainedValues
            IrStmt.ReactiveLifetime.PRESERVE -> preservedValues
        }
        var cell = azSync(store) { store[key] }
        if (cell == null) {
            val initLock = azSync(reactiveInitLocks) {
                reactiveInitLocks.getOrPut(key) { Mutex() }
            }
            initLock.lock()
            try {
                cell = azSync(store) { store[key] }
                if (cell == null) {
                    val initial = materializeDeclared(type, evalExpr(initializer))
                    val created = ReactiveCell(initial)
                    azSync(store) { store[key] = created }
                    cell = created
                }
            } finally {
                initLock.unlock()
            }
        }
        defineVar(name, ReactiveBinding(cell))
    }

    private suspend fun rawBinding(name: String): Any? {
        val scopes = state().scopes
        for (i in scopes.indices.reversed()) {
            if (name in scopes[i]) return scopes[i][name]
        }
        return null
    }

    private suspend fun registerReactiveEffect(stmt: IrStmt.Effect) {
        val ownerEffects = state().activeReactiveEffects.lastOrNull()
            ?: error("effect #${stmt.id} executed outside a react owner")
        val effect = RuntimeEffect(stmt.id, stmt.body, stmt.automatic, stmt.dependencies, stmt.condition)
        ownerEffects.add(effect)
        runReactiveEffect(effect)
    }

    private suspend fun runReactiveEffect(effect: RuntimeEffect, collectDependencies: Boolean = effect.automatic) {
        azSync(effect) {
            if (effect.running) error("reactive cycle detected in effect #${effect.id}")
            effect.running = true
        }
        val st = state()
        val previousCollector = st.effectDependencyCollector
        val observed = linkedSetOf<ReactiveCell>()
        unsubscribe(effect)
        st.effectDependencyCollector = if (collectDependencies) observed else null
        try {
            if (!collectDependencies) bindExplicitDependencies(effect)

            // A conditional effect acts on the transition, not on the value: it
            // runs when the condition becomes true and stays quiet while it
            // remains true, re-arming once it goes false again. Without the edge,
            // `effect closing == true { exit() }` would fire on every evaluation
            // for as long as `closing` held.
            val condition = effect.condition
            val fire = if (condition == null) {
                true
            } else {
                val owner = state().reactiveOwners.lastOrNull()
                    ?: error("conditional effect #${effect.id} ran outside a react owner")
                val edgeKey = ReactiveSlotKey(owner, "effect#${effect.id}")
                val nowTrue = evalExpr(condition) == true
                val wasTrue = azSync(effectConditionEdges) {
                    effectConditionEdges[edgeKey] ?: false
                }
                azSync(effectConditionEdges) { effectConditionEdges[edgeKey] = nowTrue }
                nowTrue && !wasTrue
            }

            if (fire) {
                pushScope()
                val signal = try {
                    executeBody(effect.body)
                } finally {
                    popScope()
                }
                if (signal is ControlSignal) error("effect #${effect.id} cannot return, break, or continue")
            }
        } finally {
            st.effectDependencyCollector = previousCollector
            if (collectDependencies) {
                effect.dependencies.addAll(observed)
            }
            subscribe(effect)
            azSync(effect) { effect.running = false }
        }
    }

    /** Resolves explicit names to their current cells, including lazy derived values. */
    private suspend fun bindExplicitDependencies(effect: RuntimeEffect) {
        for (name in effect.explicitDependencies) {
            when (val binding = rawBinding(name)) {
                is ReactiveBinding -> effect.dependencies.add(binding.cell)
                is LazyBinding -> {
                    lookupVar(name) // Initialize or refresh its derived dependency set.
                    effect.dependencies.addAll(binding.dependencies.keys)
                }
            }
        }
    }

    private fun subscribe(effect: RuntimeEffect) {
        for (cell in effect.dependencies) azSync(cell) { cell.effects.add(effect) }
    }

    private fun unsubscribe(effect: RuntimeEffect) {
        for (cell in effect.dependencies) azSync(cell) { cell.effects.remove(effect) }
        effect.dependencies.clear()
    }

    /**
     * The key a union member reads and writes.
     *
     * A union's members share one storage slot, so they share one key. This
     * interpreter holds values rather than bytes, so reading a member other than
     * the one last written currently yields that value instead of a
     * reinterpretation of its bits. That is a gap here, not in the language:
     * once the self-hosted compiler gives the interpreter a real memory model
     * this becomes a genuine reinterpretation, as it already is on LLVM.
     */
    private fun unionSlotKey(receiver: Map<*, *>): String? {
        val typeName = receiver["__type"] as? String ?: return null
        return if (structs[typeName]?.isUnion == true) UNION_SLOT else null
    }

    /**
     * `Hash`'s value for a built-in type.
     *
     * An integer hashes to itself, a float to its bit pattern - so `0.0` and
     * `-0.0` hash apart exactly as they compare apart. A pack never reaches
     * here: it supplies its own `hash`, derived or written.
     */
    /**
     * The values LLVM and Wasm compute: an integer, char or bool is its value, a
     * float its bit pattern, and a string the 64-bit FNV-1a of its UTF-8 bytes.
     */
    private fun primitiveHash(value: Any?): Long = when (value) {
        null -> 0L
        is Long -> value
        is Boolean -> if (value) 1L else 0L
        is String -> value.encodeToByteArray().fold(FNV_OFFSET) { h, b -> (h xor (b.toLong() and 0xFF)) * FNV_PRIME }
        is Double -> value.toRawBits()
        is Float -> value.toRawBits().toLong() and 0xFFFFFFFFL
        is AzoraChar -> value.code.toLong()
        else -> value.hashCode().toLong()
    }

    /** Whether literal digits [text] of [type] are a 64-bit value: a `ULong` up to 2^64 - 1. */
    private fun fitsSixtyFourBits(text: String, type: IrType): Boolean {
        val integer = type as? IrType.Integer ?: return false
        if (integer.bits > 64) return false
        val digits = text.replace("_", "")
        // `Long::minValue` is written `-9223372036854775808`: a signed text that
        // a `Long` holds exactly, though its magnitude alone does not.
        return if (integer.signed) digits.toLongOrNull() != null else digits.toULongOrNull() != null
    }

    private suspend fun evalExpr(expr: IrExpr): Any? {
        val value = when (expr) {
            IrExpr.UnitLiteral -> kotlin.Unit
            // `Cent` and `UCent` are 128 bits, held as a [WideInt] from their own digits.
            is IrExpr.IntLiteral if isWide(expr.type) -> WideInt.parse(expr.text ?: expr.value.toString(), 128, isSignedWide(expr.type))
            is IrExpr.IntLiteral -> expr.text?.let {
                // The interpreter's integers are `Long`s. A `ULong` past
                // `Long.MAX` is still 64 bits, held as their pattern - its
                // `value` - as every unsigned 64-bit value here is.
                if (fitsSixtyFourBits(it, expr.type)) expr.value
                else error("a ${expr.type} literal '$it' is wider than this backend evaluates")
            } ?: expr.value
            // A `Float` literal is the nearest `Float`, as the native targets read it.
            is IrExpr.DoubleLiteral -> if (expr.type == IrType.Float) expr.value.toFloat() else expr.value
            is IrExpr.StringLiteral -> expr.value
            is IrExpr.EnumLiteral -> expr.variant
            is IrExpr.BoolLiteral -> expr.value
            is IrExpr.CharLiteral -> AzoraChar(expr.value)
            is IrExpr.EnumToString -> formatValue(evalExpr(expr.value))
            is IrExpr.Var -> lookupVar(expr.name)
            is IrExpr.Unary -> {
                val operand = evalExpr(expr.operand)
                when (expr.op) {
                    IrUnaryOp.NEG -> when (operand) {
                        is Long -> -operand
                        is Double -> -operand
                        is WideInt -> -operand
                        else -> error("Cannot negate $operand")
                    }
                    IrUnaryOp.NOT -> !(operand as Boolean)
                    IrUnaryOp.BIT_NOT -> when (operand) {
                        is Long -> operand.inv()
                        is WideInt -> operand.inv()
                        else -> error("Cannot bitwise-NOT $operand")
                    }
                }
            }
            is IrExpr.IncDec -> {
                val old = lookupVar(expr.target.name)
                val updated = when (old) {
                    is WideInt -> old + WideInt.of(expr.delta.toLong(), 128, old.signed)
                    is Long -> expr.type.wrapInteger(old + expr.delta)
                    is Double -> old + expr.delta.toDouble()
                    is Float -> old + expr.delta.toFloat()
                    else -> error("Cannot increment or decrement $old")
                }
                assignVar(expr.target.name, updated)
                if (expr.prefix) updated else old
            }
            is IrExpr.Binary -> evalBinary(expr)
            is IrExpr.Call -> evalCall(expr).let { if (expr.type == IrType.Unit) kotlin.Unit else it }
            is IrExpr.ArrayLiteral -> {
                val values = mutableListOf<Any?>()
                for (element in expr.elements) {
                    if (element is IrExpr.Spread) {
                        val array = evalExpr(element.array)
                        if (array !is List<*>) error("spread requires an array, got $array")
                        values.addAll(array)
                    } else {
                        values.add(evalExpr(element))
                    }
                }
                values
            }
            is IrExpr.SetLit -> expr.elements.map { evalExpr(it) }.distinct().toMutableList()
            is IrExpr.MapLit -> {
                val map = linkedMapOf<Any?, Any?>()
                for ((k, v) in expr.entries) map[evalExpr(k)] = evalExpr(v)
                map
            }
            is IrExpr.Index -> {
                val target = evalExpr(expr.target)
                val key = evalExpr(expr.index)
                when (target) {
                    is MutableMap<*, *> -> {
                        // A pack instance (e.g. an `ArrayList` behind a `List`-typed
                        // value) indexes through its `oper[]` (`Type_index`), not a
                        // raw key lookup on the struct's field map.
                        val structType = target["__type"] as? String
                        val indexFn = structType?.let { functions["${it}_index"] }
                        if (indexFn != null) {
                            executeFunction(indexFn, listOf(target, key))
                        } else {
                            @Suppress("UNCHECKED_CAST")
                            (target as MutableMap<Any?, Any?>)[key]
                        }
                    }
                    is MutableList<*> -> target[slot(key, target.size)]
                    is Pointer -> target.buffer[target.index + (key as Long).toInt()]
                    // Code point `i`, as LLVM and WebAssembly read it.
                    is String -> CodePoints.of(target).let { codes -> AzoraChar(codes[slot(key, codes.size)]) }
                    else -> error("Cannot index into $target")
                }
            }
            is IrExpr.Member -> {
                var receiver = evalExpr(expr.target)
                // Auto-deref: member access on a pointer reads through it (`p.v` == `(*p).v`).
                if (receiver is Pointer) receiver = receiver.value
                // `Hash`'s member on a primitive. A pack supplies its own, so
                // only the built-in value types are answered here - this is the
                // runtime half of `bridge spec Hash`.
                if (expr.name.isIntrinsic("hash") && receiver !is Map<*, *>) {
                    // A Float is held as a Double here; it hashes as the Float it is.
                    val value = if (expr.target.type == IrType.Float && receiver is Number) receiver.toFloat() else receiver
                    return@evalExpr primitiveHash(value)
                }
                when (receiver) {
                    is MutableList<*> -> when (expr.name) {
                        "length", "size" -> receiver.size.toLong()
                        "data" -> {
                            @Suppress("UNCHECKED_CAST")
                            Pointer(receiver as MutableList<Any?>, 0)
                        }
                        else -> error("no member '${expr.name}' on array")
                    }
                    is String -> when (expr.name) {
                        "length", "size" -> CodePoints.count(receiver).toLong()
                        else -> error("no member '${expr.name}' on string")
                    }
                    is Map<*, *> -> {
                        val typeName = receiver["__type"] as? String
                        unionSlotKey(receiver)?.let { slot ->
                            @Suppress("UNCHECKED_CAST")
                            return@evalExpr (receiver as Map<String, Any?>)[slot]
                        }
                        if (typeName != null && receiver.containsKey(expr.name)) {
                            @Suppress("UNCHECKED_CAST")
                            return@evalExpr (receiver as Map<String, Any?>)[expr.name]
                        }
                        // A computed property (`prop size = self._size`) is dispatched
                        // before the generic map fallbacks so a spec-typed value (e.g.
                        // `m: Map` backed by a `LinkedHashMap`) reads the pack's own
                        // `.size`, not the struct field count.
                        if (typeName != null) {
                            val propFunc = functions["${typeName}_prop_${expr.name}"]
                                ?: functions["${typeName}_${expr.name}"]
                            if (propFunc != null && propFunc.params.size == 1) {
                                return@evalExpr executeFunction(propFunc, listOf(receiver))
                            }
                        }
                        when (expr.name) {
                            "length", "size" -> return@evalExpr receiver.size.toLong()
                            "isEmpty" -> return@evalExpr receiver.isEmpty()
                            "isNotEmpty" -> return@evalExpr receiver.isNotEmpty()
                        }
                        @Suppress("UNCHECKED_CAST")
                        val result = (receiver as Map<String, Any?>)[expr.name]
                        // Fallback: if no field, check for prop method on the struct type.
                        if (result == null && receiver.containsKey("__type") == false) {
                            // For non-node structs, check Type_prop_name
                            val propKey = receiver.keys.firstOrNull()
                            // Can't easily get the type name for plain structs; skip for now.
                        }
                        result
                    }
                    else -> {
                        // A primitive has no runtime type tag, so a property
                        // extension on one (`prop seconds[self: Int&]`) is found
                        // through the receiver's static type instead.
                        val propFunc = functions["${expr.target.type}_${expr.name}"]
                        if (propFunc != null && propFunc.params.size == 1) {
                            executeFunction(propFunc, listOf(receiver))
                        } else {
                            error("no member '${expr.name}' on $receiver")
                        }
                    }
                }
            }
            is IrExpr.StructCtor -> {
                val map = linkedMapOf<String, Any?>()
                map["__type"] = expr.name
                if (structs[expr.name]?.isUnion == true) {
                    map[UNION_SLOT] = expr.args.firstOrNull()?.let { evalExpr(it) }
                } else {
                    try {
                        for (i in expr.fieldNames.indices) {
                            map[expr.fieldNames[i]] = evalExpr(expr.args[i])
                        }
                    } catch (error: AzoraThrownException) {
                        // Only completed fields exist. The enclosing pack's
                        // custom dtor cannot run before construction succeeds.
                        for (value in map.values.toList().asReversed()) {
                            if (value is Map<*, *> || value is Pointer) destroyOwned(value)
                        }
                        throw error
                    }
                }
                // A `ctor .()` is not run here. Lowering calls it where a
                // construction asks for it (`ctorRunSymbol`), for every backend.
                map
            }
            is IrExpr.TupleLit -> expr.elements.map { evalExpr(it) }
            // A Var<...> holds exactly one value; `var(a, b, …)` holds the first. Its static type is
            // Variant over all candidate element types; at runtime it is just the held value, so
            // `when v { is T -> … }` becomes a runtime type test.
            is IrExpr.VariantLit -> if (expr.elements.isEmpty()) null else evalExpr(expr.elements.first())
            is IrExpr.TupleAccess -> {
                @Suppress("UNCHECKED_CAST")
                val list = evalExpr(expr.target) as List<Any?>
                list[expr.index]
            }
            is IrExpr.IfExpr -> {
                if (evalExpr(expr.condition) as Boolean) evalExpr(expr.thenExpr)
                else evalExpr(expr.elseExpr)
            }
            is IrExpr.CatchExpr -> {
                try { evalExpr(expr.expr) } catch (e: AzoraThrownException) { evalExpr(expr.fallback) }
            }
            is IrExpr.NumCast if isWide(expr.type) || evalTypeIsWide(expr.value.type) -> wideCast(evalExpr(expr.value), expr.value.type, expr.type)
            is IrExpr.NumCast -> {
                val v = evalExpr(expr.value)
                val n: Number? = when (v) {
                    is Number -> v
                    is AzoraChar -> v.code
                    is Boolean -> if (v) 1 else 0
                    else -> null // pointer-ish FFI cast - no interpreter meaning, pass through
                }
                if (n == null) v else when (expr.type) {
                    IrType.Int, IrType.UInt -> n.toInt().toLong()
                    IrType.Byte, IrType.UByte -> n.toByte().toLong()
                    IrType.Short, IrType.UShort -> n.toShort().toLong()
                    IrType.Long, IrType.ULong, IrType.Cent, IrType.UCent, IrType.ISize, IrType.USize -> n.toLong()
                    IrType.Float -> n.toFloat()
                    IrType.Double, IrType.Quad -> n.toDouble()
                    IrType.Char -> AzoraChar(n.toInt())
                    else -> v
                }
            }
            is IrExpr.Lambda -> {
                val st = state()
                run {
                    // A value capture (`[n]`, `[n.clone()]`, `[take n]`) is the
                    // closure's own, taken now - so it is snapshotted into a scope
                    // of its own rather than read back through the scope chain,
                    // where a later write to the original would reach it.
                    val scopes = st.scopes.toMutableList()
                    var ownedCaptures = mutableMapOf<String, Any?>()
                    if (expr.valueCaptures.isNotEmpty()) {
                        val snapshot = mutableMapOf<String, Any?>()
                        for (name in expr.valueCaptures) {
                            val holder = st.scopes.lastOrNull { it.containsKey(name) } ?: continue
                            val value = holder[name]
                            val initializer = expr.captureInitializers[name]
                            snapshot[name] = if (initializer != null) {
                                evalExpr(initializer)
                            } else if (name in expr.cloneCaptures) {
                                deepCopy(value)
                            } else {
                                value
                            }
                        }
                        if (snapshot.isNotEmpty()) scopes.add(snapshot)
                        ownedCaptures = snapshot
                    }
                    Closure(expr.params, expr.body, scopes, (expr.type as? IrType.Function)?.ret ?: IrType.Unit,
                        ClosureLifetime(ownedCaptures))
                }
            }
            is IrExpr.Await -> {
                val task = evalExpr(expr.value)
                when (task) {
                    is TaskHandle -> task.deferred.await()
                    is Closure -> {
                        val scope = coroutineScope ?: error("await used outside of the interpreter's runBlocking scope")
                        // Legacy `await task { ... }`: run the thunk as a structured child.
                        scope.async(context = childState()) { invokeClosure(task) }.await()
                    }
                    else -> error("await requires Task<T>, got $task")
                }
            }
            is IrExpr.SlotPattern -> error("SlotPattern should be handled by when matching, not evaluated")
            is IrExpr.Spread -> error("Spread should be handled by evalCall, not evaluated directly")
            is IrExpr.StringTemplate -> {
                val sb = StringBuilder()
                for (part in expr.parts) {
                    when (part) {
                        is IrExpr.IrTemplatePart.Literal -> sb.append(part.text)
                        is IrExpr.IrTemplatePart.Expr -> sb.append(formatTyped(evalExpr(part.expr), part.expr.type))
                    }
                }
                sb.toString()
            }
            is IrExpr.MethodCall -> {
                val receiver = evalExpr(expr.target)
                val args = expr.args.map { evalExpr(it) }
                if (receiver is Map<*, *>) {
                    // A pack instance carries its concrete type in `__type`; dispatch a
                    // spec-typed call (e.g. `xs.add(4)` where `xs: MutableList`) to the
                    // concrete impl (`ArrayList_add`) rather than a builtin.
                    val structType = receiver["__type"] as? String
                    if (structType != null) {
                        val func = functions["${structType}_${expr.name}"]
                        if (func != null) {
                            return executeFunction(func, listOf(receiver) + args)
                        }
                    }
                }
                when {
                    // `Hash`'s member reached as a call, for a receiver whose
                    // own type does not supply one.
                    expr.name.isIntrinsic("hash") && args.isEmpty() -> primitiveHash(receiver)
                    receiver is String -> when (expr.name) {
                        "toUpperCase" -> receiver.uppercase()
                        "toLowerCase" -> receiver.lowercase()
                        "contains" -> receiver.contains(args[0] as String)
                        "startsWith" -> receiver.startsWith(args[0] as String)
                        "endsWith" -> receiver.endsWith(args[0] as String)
                        "trim" -> receiver.trim()
                        "replace" -> receiver.replace(args[0] as String, args[1] as String)
                        "split" -> receiver.split(args[0] as String).toMutableList()
                        "indexOf" -> receiver.indexOf(args[0] as String).toLong()
                        else -> error("no method '${expr.name}' on String")
                    }
                    receiver is MutableMap<*, *> -> {
                        @Suppress("UNCHECKED_CAST")
                        val map = receiver as MutableMap<Any?, Any?>
                        when (expr.name) {
                            "get" -> map[args[0]]
                            "put" -> { map[args[0]] = args[1]; null }
                            "containsKey" -> map.containsKey(args[0])
                            "clear" -> { map.clear(); null }
                            "isEmpty" -> map.isEmpty()
                            "isNotEmpty" -> map.isNotEmpty()
                            else -> error("no method '${expr.name}' on map")
                        }
                    }
                    receiver is MutableList<*> -> {
                        @Suppress("UNCHECKED_CAST")
                        val list = receiver as MutableList<Any?>
                        if (expr.target.type is IrType.Set) {
                            return@evalExpr when (expr.name) {
                                "add" -> if (list.contains(args[0])) false else { list.add(args[0]); true }
                                "remove" -> list.remove(args[0])
                                "contains" -> list.contains(args[0])
                                "clear" -> { list.clear(); null }
                                "isEmpty" -> list.isEmpty()
                                "isNotEmpty" -> list.isNotEmpty()
                                else -> error("no method '${expr.name}' on set")
                            }
                        }
                        when (expr.name) {
                            "add" -> { list.add(args[0]); null }
                            // `List`/`MutableList` positional access (spec methods).
                            "get" -> list[(args[0] as Long).toInt()]
                            "set" -> {
                                val index = (args[0] as Long).toInt()
                                val previous = list[index]
                                list[index] = args[1]
                                destroyOwned(previous)
                                null
                            }
                            "removeAt" -> list.removeAt((args[0] as Long).toInt())
                            "removeFirst" -> list.removeAt(0)
                            "removeLast", "pop" -> list.removeAt(list.size - 1)
                            "clear" -> { destroyOwned(list); null }
                            "first" -> list.first()
                            "last" -> list.last()
                            "size" -> list.size.toLong()
                            "insert" -> { list.add((args[0] as Long).toInt(), args[1]); null }
                            // An index outside the array removes nothing. The
                            // native lowering skips it rather than trapping, and
                            // the two have to mean the same thing - throwing
                            // here surfaced as a JVM stack trace, which is not a
                            // result the language defines.
                            "remove" -> {
                                val at = (args[0] as Long).toInt()
                                if (at in list.indices) destroyOwned(list.removeAt(at))
                                null
                            }
                            "contains" -> list.contains(args[0])
                            "indexOf" -> list.indexOf(args[0]).toLong()
                            "isEmpty" -> list.isEmpty()
                            "isNotEmpty" -> list.isNotEmpty()
                            "fill" -> {
                                // `arr().fill(count)` - pre-allocate `count` null slots.
                                val count = (args[0] as Long).toInt()
                                repeat(count) { list.add(null) }
                                list
                            }
                            else -> error("no method '${expr.name}' on array")
                        }
                    }
                    else -> error("no method '${expr.name}' on $receiver")
                }
            }
        }
        return if (value is Long) expr.type.wrapInteger(value) else value
    }

    private fun materializeDeclared(type: IrType, value: Any?): Any? {
        // Values bound to a `List`/`Set`/`Map`-typed slot keep their native runtime
        // representation (a raw list or map): the interpreter supports positional
        // access, membership, mutation, and key lookup on those directly. Wrapping a
        // raw value in a `{__type, …}` struct would have no matching accessor method
        // and read back as null.
        return value
    }

    /**
     * The operator a value's *runtime* type declares, or null to fall through.
     *
     * A generic body is compiled once with its type parameter erased, so
     * `a + b` inside `func<T> total(…) where T: Arithmetic` reaches the
     * interpreter as a built-in add over two pack values. The bound guaranteed
     * the operator exists; this is where it is found, from the `__type` the
     * value carries.
     *
     * The mangled symbol is the one `SymbolCollector` registered, so a hit here
     * calls exactly the member a concrete call site would have called.
     */
    private suspend fun dispatchOperatorOnRuntimeType(op: IrBinaryOp, left: Any?, right: Any?): Any? {
        val receiver = left as? MutableMap<*, *> ?: return null
        val typeName = receiver["__type"] as? String ?: return null
        val symbol = binaryOperatorSymbol(op) ?: return null
        val operandType = (right as? MutableMap<*, *>)?.get("__type") as? String
        val candidates = listOfNotNull(
            operandType?.let { "${typeName}_${mangleMethodSymbol("$symbol@$it")}" },
            "${typeName}_${mangleMethodSymbol(symbol)}",
        )
        val target = candidates.firstNotNullOfOrNull { functions[it] } ?: return null
        return executeFunction(target, listOf(left, right))
    }

    private fun isWide(type: IrType): Boolean = (type as? IrType.Integer)?.bits == 128

    private fun evalTypeIsWide(type: IrType): Boolean = isWide((type as? IrType.Nullable)?.inner ?: type)

    private fun isSignedWide(type: IrType): Boolean = (type as? IrType.Integer)?.signed ?: true

    /** [value], a number of [type], as a 128-bit value of [target]'s signedness. */
    private fun widened(value: Any?, type: IrType, target: IrType): WideInt {
        val signed = isSignedWide(target)
        return when (value) {
            is WideInt -> value.at(128, signed)
            // A 64-bit unsigned value is held as its bit pattern: zero-extended.
            is Long -> if (isUnsigned64(type)) WideInt.parse(value.toULong().toString(), 128, signed)
                else WideInt.of(value, 128, signed)
            is AzoraChar -> WideInt.of(value.code.toLong(), 128, signed)
            is Double -> wideOfDouble(value, signed)
            is Float -> wideOfDouble(value.toDouble(), signed)
            is Number -> WideInt.of(value.toLong(), 128, signed)
            else -> error("Cannot read $value as a 128-bit integer")
        }
    }

    /** A float truncated toward zero, then wrapped to 128 bits as every conversion wraps. */
    private fun wideOfDouble(value: Double, signed: Boolean): WideInt {
        if (value.isNaN() || value.isInfinite()) return WideInt.of(0, 128, signed)
        val whole = kotlin.math.truncate(value)
        val two64 = 18446744073709551616.0
        val high = kotlin.math.floor(whole / two64)
        val low = whole - high * two64
        return (WideInt.of(high.toLong(), 128, signed).shiftedLeft(64) +
            WideInt.parse(low.toULong().toString(), 128, signed))
    }

    /** `x as T` where either side is `Cent`/`UCent`: widened, truncated or read as a float. */
    private fun wideCast(value: Any?, from: IrType, to: IrType): Any? {
        if (value == null) return null
        // Into an erased slot (`as Any`, where a native target makes a cell):
        // the slot holds the value itself, all 128 bits of it.
        if (to == IrType.Any || to == IrType.Nullable(IrType.Any)) return value
        if (isWide(to)) return widened(value, from, to)
        val wide = value as? WideInt ?: return value
        return when (to) {
            IrType.Float -> wide.toString().toDouble().toFloat()
            IrType.Double, IrType.Quad -> wide.toString().toDouble()
            IrType.Char -> AzoraChar(wide.toLong().toInt())
            else -> to.wrapInteger(wide.toLong())
        }
    }

    /** `a op b` at 128 bits: `Cent`/`UCent` arithmetic wraps modulo 2^128 and divides toward zero. */
    private fun wideBinary(expr: IrExpr.Binary, left: Any?, right: Any?): Any {
        val operandType = listOf(expr.left.type, expr.right.type, expr.type).firstOrNull(::isWide) ?: IrType.Cent
        if (expr.op == IrBinaryOp.SHL || expr.op == IrBinaryOp.SHR) {
            val count = (right as? Number)?.toLong() ?: (right as WideInt).toLong()
            check(count in 0..127) { "panic: integer shift count is outside the operand width" }
            val value = widened(left, expr.left.type, operandType)
            return if (expr.op == IrBinaryOp.SHL) value.shiftedLeft(count.toInt()) else value.shiftedRight(count.toInt())
        }
        val a = widened(left, expr.left.type, operandType)
        val b = widened(right, expr.right.type, operandType)
        return when (expr.op) {
            IrBinaryOp.ADD -> a + b
            IrBinaryOp.SUB -> a - b
            IrBinaryOp.MUL -> a * b
            IrBinaryOp.DIV -> { if (b.isZero()) throw AzoraPanicException("division by zero"); a / b }
            IrBinaryOp.MOD -> { if (b.isZero()) throw AzoraPanicException("division by zero"); a % b }
            IrBinaryOp.EQ -> a == b
            IrBinaryOp.NEQ -> a != b
            IrBinaryOp.LT -> a < b
            IrBinaryOp.LTE -> a <= b
            IrBinaryOp.GT -> a > b
            IrBinaryOp.GTE -> a >= b
            IrBinaryOp.BIT_AND -> a and b
            IrBinaryOp.BIT_OR -> a or b
            IrBinaryOp.BIT_XOR -> a xor b
            else -> error("Cannot apply ${expr.op} to 128-bit integers")
        }
    }

    private suspend fun evalBinary(expr: IrExpr.Binary): Any {
        // Short-circuit logical operators: the right operand must not be evaluated
        // when the left already determines the result (matches the codegen backends).
        if (expr.op == IrBinaryOp.AND) {
            return (evalExpr(expr.left) as Boolean) && (evalExpr(expr.right) as Boolean)
        }
        if (expr.op == IrBinaryOp.OR) {
            return (evalExpr(expr.left) as Boolean) || (evalExpr(expr.right) as Boolean)
        }

        val left = evalExpr(expr.left)
        val right = evalExpr(expr.right)

        // A null on either side is an optional's comparison, which the general path makes.
        if ((left is WideInt || right is WideInt) && left != null && right != null) return wideBinary(expr, left, right)

        // A generic body sees its type parameter erased, so `a + b` inside
        // `func<T> total(…) where T: Arithmetic` lowered to the built-in add
        // with no chance to find the operator. The values know their own type at
        // runtime, so the operator is looked up here - which is the same reason
        // the interpreter already compares erased values at runtime.
        dispatchOperatorOnRuntimeType(expr.op, left, right)?.let { return it }

        if (left is Long && right is Long && expr.op in setOf(IrBinaryOp.SHL, IrBinaryOp.SHR)) {
            val width = maxOf(
                (expr.left.type as? IrType.Integer)?.bits ?: 64,
                (expr.right.type as? IrType.Integer)?.bits ?: 64,
            )
            check(right >= 0 && right < width) { "panic: integer shift count is outside the operand width" }
        }

        // A 64-bit unsigned value is held in a Long; dividing and ordering it
        // has to read the top bit as magnitude, as LLVM and Wasm do.
        if (left is Long && right is Long && (isUnsigned64(expr.left.type) || isUnsigned64(expr.right.type))) {
            val a = left.toULong()
            val b = right.toULong()
            when (expr.op) {
                IrBinaryOp.DIV -> return (a / b).toLong()
                IrBinaryOp.MOD -> return (a % b).toLong()
                IrBinaryOp.LT -> return a < b
                IrBinaryOp.LTE -> return a <= b
                IrBinaryOp.GT -> return a > b
                IrBinaryOp.GTE -> return a >= b
                IrBinaryOp.SHR -> return (a shr right.toInt()).toLong()
                else -> {}
            }
        }

        // A float compares as IEEE 754 says, as LLVM's ordered compares and
        // Wasm's `f64.lt` do: a NaN relates to nothing and equals nothing, and
        // `0.0 == -0.0`. Kotlin's `compareTo` and boxed `==` order NaN above
        // everything and tell the zeros apart, which is not the language's.
        if ((left is Double || right is Double) && left is Number && right is Number) {
            val a = toNum(left)
            val b = toNum(right)
            when (expr.op) {
                IrBinaryOp.LT -> return a < b
                IrBinaryOp.LTE -> return a <= b
                IrBinaryOp.GT -> return a > b
                IrBinaryOp.GTE -> return a >= b
                IrBinaryOp.EQ -> return a == b
                IrBinaryOp.NEQ -> return a != b
                else -> {}
            }
        }

        return when (expr.op) {
            IrBinaryOp.ADD -> when {
                left is String || right is String -> formatValue(left) + formatValue(right)
                left is Long && right is Long -> left + right
                left is Number && right is Number -> toNum(left) + toNum(right)
                else -> error("Cannot add $left and $right")
            }
            IrBinaryOp.SUB -> when {
                left is Long && right is Long -> left - right
                left is Number && right is Number -> toNum(left) - toNum(right)
                else -> error("Cannot subtract $left and $right")
            }
            IrBinaryOp.MUL -> when {
                // `"ab" * 3` and `3 * "ab"` repeat the text; a negative count is a failure.
                left is String && right is Number -> repeated(left, right.toLong())
                left is Number && right is String -> repeated(right, left.toLong())
                left is Long && right is Long -> left * right
                left is Number && right is Number -> toNum(left) * toNum(right)
                else -> error("Cannot multiply $left and $right")
            }
            IrBinaryOp.DIV -> when {
                left is Long && right is Long -> left / right
                left is Number && right is Number -> toNum(left) / toNum(right)
                else -> error("Cannot divide $left and $right")
            }
            IrBinaryOp.MOD -> when {
                left is Long && right is Long -> left % right
                left is Number && right is Number -> toNum(left) % toNum(right)
                else -> error("Cannot modulo $left and $right")
            }
            IrBinaryOp.EQ -> left == right
            IrBinaryOp.NEQ -> left != right
            IrBinaryOp.LT -> compare(left, right) < 0
            IrBinaryOp.LTE -> compare(left, right) <= 0
            IrBinaryOp.GT -> compare(left, right) > 0
            IrBinaryOp.GTE -> compare(left, right) >= 0
            IrBinaryOp.AND -> (left as Boolean) && (right as Boolean)
            IrBinaryOp.OR -> (left as Boolean) || (right as Boolean)
            IrBinaryOp.BIT_AND -> (left as Long) and (right as Long)
            IrBinaryOp.BIT_OR -> (left as Long) or (right as Long)
            IrBinaryOp.BIT_XOR -> (left as Long) xor (right as Long)
            IrBinaryOp.SHL -> (left as Long) shl (right as Long).toInt()
            IrBinaryOp.SHR -> (left as Long) shr (right as Long).toInt()
        }
    }

    private fun isUnsigned64(type: IrType): Boolean = type == IrType.ULong || type == IrType.USize

    private fun compare(left: Any?, right: Any?): Int {
        return when {
            left is Long && right is Long -> left.compareTo(right)
            left is Double && right is Double -> left.compareTo(right)
            left is AzoraChar && right is AzoraChar -> left.code.compareTo(right.code)
            // Lexicographic by code point, which is what `impl Order for String`
            // promises - an order, not a collation. UTF-16 order differs above
            // U+FFFF, where a surrogate sorts below U+E000..U+FFFF.
            left is String && right is String -> compareByCodePoint(left, right)
            // `false < true`, the order `impl Order for Bool` states.
            left is Boolean && right is Boolean -> left.compareTo(right)
            left is Number && right is Number -> toNum(left).compareTo(toNum(right))
            else -> error("Cannot compare $left and $right")
        }
    }

    private fun toNum(x: Any): Double = when (x) {
        is Long -> x.toDouble()
        is Double -> x
        else -> x.toString().toDouble()
    }

    /** Returns both operands as Long (if both are integer) or both as Double. */
    private fun pairNum(l: Any, r: Any): Pair<Double, Double> = toNum(l) to toNum(r)

    private suspend fun takeOwnedPlace(place: IrExpr): Any? = when (place) {
        is IrExpr.Var -> evalExpr(place).also { assignVar(place.name, null) }
        is IrExpr.Member -> {
            var receiver = evalExpr(place.target)
            if (receiver is Pointer) receiver = receiver.value
            @Suppress("UNCHECKED_CAST")
            val fields = receiver as MutableMap<String, Any?>
            fields[place.name].also { fields[place.name] = null }
        }
        is IrExpr.Index -> {
            val target = evalExpr(place.target)
            val index = (evalExpr(place.index) as Long).toInt()
            when (target) {
                is Pointer -> target.buffer[target.index + index].also { target.buffer[target.index + index] = null }
                is MutableList<*> -> {
                    @Suppress("UNCHECKED_CAST") val values = target as MutableList<Any?>
                    values[index].also { values[index] = null }
                }
                else -> error("cannot move out of $target")
            }
        }
        else -> evalExpr(place)
    }

    private suspend fun destroyOwned(value: Any?) {
        when (value) {
            is Closure -> {
                if (value.released) return
                value.released = true
                val last = azSync(value.lifetime) { --value.lifetime.references == 0 }
                if (last) for (name in value.lifetime.captures.keys.toList().asReversed()) {
                    val captured = value.lifetime.captures[name]
                    value.lifetime.captures[name] = null
                    destroyOwned(captured)
                }
            }
            is MutableList<*> -> {
                @Suppress("UNCHECKED_CAST") val elements = value as MutableList<Any?>
                for (i in elements.indices.reversed()) {
                    val element = elements[i]
                    elements[i] = null
                    destroyOwned(element)
                }
                elements.clear()
            }
            is Pointer -> {
                for (i in value.index until value.buffer.size) {
                    val element = value.buffer[i]
                    value.buffer[i] = null
                    // Pointees that are packs retain their runtime concrete type.
                    if (element is Map<*, *>) destroyOwned(element)
                }
            }
            is MutableMap<*, *> -> {
                @Suppress("UNCHECKED_CAST") val fields = value as MutableMap<String, Any?>
                val typeName = fields["__type"] as? String ?: return
                if ("__tag" in fields) {
                    for (name in fields.keys.toList().asReversed()) if (name.startsWith("__") && name !in setOf("__type", "__tag")) {
                        val element = fields[name]
                        fields[name] = null
                        destroyOwned(element)
                    }
                    return
                }
                val dtor = functions["${typeName}_dtor"]
                if (dtor != null) executeFunction(dtor, listOf(value))
                for (field in structs[typeName]?.fields.orEmpty().asReversed()) {
                    if (!field.ownsValue) continue
                    val element = fields[field.name]
                    val named = element is Map<*, *> && "__type" in element
                    val ownedPointer = element is Pointer && dtor == null && !typeName.contains("Weak")
                    if (named || ownedPointer || element is MutableList<*> || element is Closure) {
                        fields[field.name] = null
                        destroyOwned(element)
                    }
                }
            }
        }
    }

    /** [text] [count] times over, as every backend repeats a string. */
    private fun repeated(text: String, count: Long): String {
        if (count < 0) throw AzoraPanicException("a string repeated $count times: a repeat count cannot be negative")
        return text.repeat(count.toInt())
    }

    private suspend fun evalCall(expr: IrExpr.Call): Any? {
        // `a ?? b` short-circuits: `b` runs only when `a` is null.
        if (expr.name == NULL_COALESCE) {
            return evalExpr(expr.args[0]) ?: evalExpr(expr.args[1])
        }
        if (expr.name == "__take" || expr.name == "__purge") {
            val place = expr.args.single()
            val value = takeOwnedPlace(place)
            if (expr.name == "__purge") { destroyOwned(value); return null }
            return value
        }
        // Evaluate args, splicing any Spread (arr...) into individual elements.
        val args = mutableListOf<Any?>()
        for (argExpr in expr.args) {
            if (argExpr is IrExpr.Spread) {
                val arr = evalExpr(argExpr.array)
                if (arr is MutableList<*>) {
                    @Suppress("UNCHECKED_CAST")
                    args.addAll(arr as MutableList<Any?>)
                } else error("spread requires an array, got $arr")
            } else {
                args.add(evalExpr(argExpr))
            }
        }

        val atomic = listOf("_atomicLoad", "_atomicStore", "_atomicAdd", "_atomicCas")
            .firstOrNull { expr.name.isIntrinsic(it) }
        if (atomic != null) {
            val pointer = args[0] as? Pointer ?: error("atomic operation needs an allocated word")
            return azSync(pointer.buffer) {
                val old = pointer.buffer[pointer.index] as Long
                when (atomic) {
                    "_atomicLoad" -> old
                    "_atomicStore" -> { pointer.buffer[pointer.index] = IrType.Int.wrapInteger(args[1] as Long); kotlin.Unit }
                    "_atomicAdd" -> { pointer.buffer[pointer.index] = IrType.Int.wrapInteger(old + (args[1] as Long)); old }
                    else -> {
                        val matches = old == args[1]
                        if (matches) pointer.buffer[pointer.index] = IrType.Int.wrapInteger(args[2] as Long)
                        matches
                    }
                }
            }
        }

        // Value call `receiver(args)`: the receiver evaluates to a function value.
        expr.receiver?.let { recv ->
            val fn = evalExpr(recv)
            if (fn is Closure) return invokeClosure(fn, args)
            error("value is not callable: $fn")
        }

        if (expr.name == "__isCheck") {
            val value = args[0]
            val typeName = args[1] as String
            val result = when (typeName) {
                "Int", "UInt", "Byte", "UByte", "Short", "UShort", "Long", "ULong", "Cent", "UCent", "ISize", "USize" -> value is Long
                "Double", "Float", "Quad" -> value is Double
                "String" -> value is String
                "Bool" -> value is Boolean
                "Char" -> value is AzoraChar
                else -> {
                    // Check if it's a struct (Map) or slot (Map with __tag) or enum
                    value is Map<*, *>
                }
            }
            return result
        }
        if (expr.name == "__dynCast") {
            // `x as? T` - the value if it is a `T` at runtime, else null.
            val value = args[0]
            val typeName = args[1] as String
            val matches = when (typeName) {
                "Int", "UInt", "Byte", "UByte", "Short", "UShort", "Long", "ULong", "Cent", "UCent", "ISize", "USize" -> value is Long
                "Double", "Float", "Quad" -> value is Double
                "String" -> value is String
                "Bool" -> value is Boolean
                "Char" -> value is AzoraChar
                else -> value is Map<*, *> && (value["__type"] == typeName || value["__tag"] == typeName || value["__type"] == null)
            }
            return if (matches) value else null
        }
        if (expr.name == "__alloc") {
            return asPointer(args[0])
        }
        if (expr.name == "__allocBuffer") {
            // alloc T(count) - a buffer of `count` zero/null-initialized T's → T* (index 0).
            val count = (args[0] as Long).toInt()
            return Pointer(MutableList(count) { null }, 0)
        }
        if (expr.name == "__deref") {
            return (args[0] as Pointer).value
        }
        if (expr.name == "__derefAssign") {
            (args[0] as Pointer).setValue(args[1])
            return null
        }
        if (expr.name == "__ptrAdd") {
            val ptr = args[0] as Pointer
            val n = (args[1] as Long).toInt()
            return Pointer(ptr.buffer, ptr.index + n)
        }
        if (expr.name == "__ptrSub") {
            val ptr = args[0] as Pointer
            val n = (args[1] as Long).toInt()
            return Pointer(ptr.buffer, ptr.index - n)
        }
        if (expr.name == "__ptrDiff") {
            val a = args[0] as Pointer
            val b = args[1] as Pointer
            return (a.index - b.index).toLong()
        }
        if (expr.name == "__isolated") {
            return deepCopy(args[0])
        }
        // A call argument the native targets free after the call; values
        // here are collected, so it is the value itself.
        if (expr.name == "__temporary" || expr.name == "__temporaryUnlessReturned") {
            return args[0]
        }
        if (expr.name == "__inject") {
            val typeName = args[0] as String
            // Fast path: cached singleton (no suspend inside synchronized).
            val cached = azSync(singletons) { singletons[typeName] }
            if (cached != null) return cached
            // Slow path: create the singleton via its factory (outside the lock).
            val factoryName = "__singleton_${typeName.removePrefix("__")}"
            val factory = functions[factoryName]
                ?: error("No singleton factory for '$typeName' - is it declared as `solo`?")
            val instance = executeFunction(factory, emptyList())
            // putIfAbsent handles the race where another coroutine created it meanwhile.
            return azSync(singletons) { singletons.putIfAbsentCompat(typeName, instance) ?: instance }
        }
        if (expr.name == "__safeMember") {
            val target = args[0]
            val fieldName = args[1] as String
            if (target == null) return null
            return when (target) {
                is MutableList<*> -> when (fieldName) {
                    "length", "size" -> target.size.toLong()
                    "data" -> {
                        @Suppress("UNCHECKED_CAST")
                        Pointer(target as MutableList<Any?>, 0)
                    }
                    "isEmpty" -> target.isEmpty()
                    "isNotEmpty" -> target.isNotEmpty()
                    else -> error("no member '$fieldName' on array")
                }
                is String -> when (fieldName) {
                    "length", "size" -> CodePoints.count(target).toLong()
                    "isEmpty" -> target.isEmpty()
                    "isNotEmpty" -> target.isNotEmpty()
                    else -> error("no member '$fieldName' on string")
                }
                is Map<*, *> -> {
                    @Suppress("UNCHECKED_CAST")
                    (target as Map<String, Any?>)[fieldName]
                }
                else -> error("no member '$fieldName' on $target")
            }
        }
        if (expr.name == "__dbg") {
            // Debug-build line marker - pauses here while a debugger is attached.
            debugHost?.onLine(((args.firstOrNull() as? Long) ?: 0L).toInt(), snapshotLocals())
            return null
        }
        if (expr.name.isIntrinsic("print") || expr.name.isIntrinsic("println")) {
            val value = args.firstOrNull()
            val text = expr.args.firstOrNull()?.let { formatTyped(value, it.type) } ?: formatValue(value)
            write(if (expr.name.isIntrinsic("println")) text + "\n" else text)
            outputListener?.invoke(text)
            return null
        }
        if (expr.name == "__panic") {
            // Unrecoverable runtime abort.
            throw AzoraPanicException(formatValue(args.firstOrNull()))
        }
        if (expr.name.isIntrinsic("toString")) {
            return expr.args.firstOrNull()?.let { formatTyped(args.firstOrNull(), it.type) } ?: formatValue(args.firstOrNull())
        }

        // std.os - the process and its surroundings. Implemented here rather
        // than as C declarations because `azora run` goes through this
        // interpreter, which has no FFI to call them with.
        if (expr.name.isIntrinsic("envVar")) return osEnvVar(args[0] as String) ?: ""
        if (expr.name.isIntrinsic("hasEnvVar")) return osEnvVar(args[0] as String) != null
        if (expr.name.isIntrinsic("setEnvVar")) {
            return osSetEnvVar(args[0] as String, args[1] as String)
        }
        if (expr.name.isIntrinsic("currentDirectory")) return osCurrentDirectory()
        if (expr.name.isIntrinsic("changeDirectory")) return osChangeDirectory(args[0] as String)
        if (expr.name.isIntrinsic("processId")) return osProcessId().toLong()
        // std.filesystem. Each bridge reports failure as the *name* of a
        // FileError variant in its first slot, so the platform-to-language error
        // mapping happens once, in FsAccess, and is read back once, in `_raise`.
        // These bridges are private to their modules, and a bridge keeps the
        // name it declares, underscore included: `_fsRead`, not `fsRead`.
        if (expr.name.isIntrinsic("_fsRead")) {
            val result = fsReadText(args[0] as String)
            // Error name, newline, contents - the encoding std.filesystem reads.
            return (result.error ?: "") + "\n" + (result.value ?: "")
        }
        if (expr.name.isIntrinsic("_fsReadBytes")) {
            val result = fsReadBytes(args[0] as String)
            val bytes = result.value
            if (bytes == null) return mutableListOf<Any?>(1L)
            val out = ArrayList<Any?>(bytes.size + 1)
            out.add(0L)
            for (byte in bytes) out.add(byte.toLong())
            return out
        }
        if (expr.name.isIntrinsic("_fsWrite")) {
            return fsWriteText(args[0] as String, args[1] as String, args[2] as Boolean) ?: ""
        }
        if (expr.name.isIntrinsic("_fsList")) {
            val result = fsList(args[0] as String)
            val out = mutableListOf<Any?>(result.error ?: "")
            result.value?.forEach { out.add(it) }
            return out
        }
        if (expr.name.isIntrinsic("_fsStat")) {
            val result = fsStat(args[0] as String)
            val info = result.value
                ?: return mutableListOf<Any?>(result.error ?: "ReadFailed", "", "", "", "")
            return mutableListOf<Any?>(
                "",
                info.kind,
                info.size.toString(),
                info.modifiedSeconds.toString(),
                info.modifiedNanoseconds.toString(),
            )
        }
        if (expr.name.isIntrinsic("_fsExists")) return fsExists(args[0] as String)
        if (expr.name.isIntrinsic("_fsMutate")) {
            return fsMutate(args[0] as String, args[1] as String, args[2] as String) ?: ""
        }
        if (expr.name.isIntrinsic("_fsPathQuery")) {
            val argument = args[1] as String
            val result = when (args[0] as String) {
                "canonical" -> fsCanonical(argument)
                "temporaryDirectory" -> fsTemporaryDirectory()
                "createTemporaryDirectory" -> fsCreateTemporaryDirectory(argument)
                else -> FsOutcome.failed("Unsupported")
            }
            return mutableListOf<Any?>(result.error ?: "", result.value ?: "")
        }
        if (expr.name.isIntrinsic("_commandParts")) {
            val result = osRunCommand(args[0] as String)
            // Exit code, started, output - one per line, output last because it
            // is the only one that can contain a newline.
            return "${result.exitCode}\n${result.started}\n${result.output}"
        }
        // A `String` is counted and indexed in code points (user decision,
        // 2026-11-07), as LLVM and WebAssembly count its UTF-8.
        if (expr.name.isIntrinsic("stringLength")) return CodePoints.count(args[0] as String).toLong()
        if (expr.name.isIntrinsic("charAt")) {
            val text = args[0] as String
            val index = (args[1] as Number).toInt()
            val codes = CodePoints.of(text)
            return AzoraChar(codes[slot(index.toLong(), codes.size)])
        }
        if (expr.name.isIntrinsic("substring")) {
            val text = args[0] as String
            val start = (args[1] as Number).toInt()
            val end = (args[2] as Number).toInt()
            val count = CodePoints.count(text)
            if (start < 0 || end > count || start > end) {
                throw AzoraPanicException("substring $start..<$end out of bounds for size $count")
            }
            return text.substring(CodePoints.offset(text, start), CodePoints.offset(text, end))
        }
        if (expr.name.isIntrinsic("ord")) return (args[0] as AzoraChar).code.toLong()
        if (expr.name.isIntrinsic("chr")) return AzoraChar((args[0] as Number).toInt())
        if (expr.name.isIntrinsic("isDigit")) return (args[0] as AzoraChar).code in '0'.code..'9'.code
        // Low-level string intrinsics used by std.string's free-function wrappers.
        if (expr.name.isIntrinsic("startsWith")) return (args[0] as String).startsWith(args[1] as String)
        if (expr.name.isIntrinsic("endsWith")) return (args[0] as String).endsWith(args[1] as String)
        if (expr.name.isIntrinsic("contains")) return (args[0] as String).contains(args[1] as String)
        if (expr.name.isIntrinsic("indexOf")) {
            val text = args[0] as String
            val at = text.indexOf(args[1] as String)
            return if (at < 0) -1L else CodePoints.index(text, at).toLong()
        }
        if (expr.name.isIntrinsic("toChars")) return CodePoints.of(args[0] as String).mapTo(mutableListOf<Any?>()) { AzoraChar(it) }
        if (expr.name.isIntrinsic("fromChars")) {
            @Suppress("UNCHECKED_CAST")
            return CodePoints.text((args[0] as List<AzoraChar>).map { it.code })
        }
        if (expr.name.isIntrinsic("isAlpha")) return (args[0] as AzoraChar).code.let { it in 'A'.code..'Z'.code || it in 'a'.code..'z'.code }
        // `Array::fill<T>(count)` - allocate `count` slots holding T's zero value,
        // the one a field without a default starts at.
        if (expr.name.isIntrinsic("Array_fill")) {
            val count = (args[0] as Number).toInt()
            val zero: Any? = when ((expr.type as? IrType.Array)?.element) {
                is IrType.Integer, is IrType.ISize, is IrType.USize -> 0L
                is IrType.Double, is IrType.Float -> 0.0
                is IrType.String -> ""
                is IrType.Bool -> false
                is IrType.Char -> AzoraChar(0)
                else -> null
            }
            return MutableList<Any?>(count) { zero }
        }
        if (expr.name.isIntrinsic("async")) {
            val thunk = args.firstOrNull() as? Closure ?: error("async expects a task body")
            val scope = coroutineScope ?: error("async used outside of the interpreter's structured scope")
            return TaskHandle(scope.async(context = childState()) { invokeClosure(thunk) })
        }
        if (expr.name.isIntrinsic("concurrency_cancel")) {
            (args.firstOrNull() as? TaskHandle)?.deferred?.cancel()
            return null
        }
        if (expr.name == "__delay") {
            // Cooperative: the task yields the thread for the duration, so other
            // tasks in the same scope make progress.
            val ms = when (val v = args.firstOrNull()) {
                is Long -> v
                is Int -> v.toLong()
                is Double -> v.toLong()
                else -> 0L
            }
            if (ms > 0) delay(ms)
            return null
        }
        if (expr.name == "__launch") {
            // `launch { … }` - start a fire-and-forget task; joined before interpret() returns.
            val thunk = args[0] as? Closure ?: error("launch expects a task body")
            val scope = coroutineScope ?: error("launch used outside of the interpreter's runBlocking scope")
            val deferred = scope.async(context = childState()) { invokeClosure(thunk) }
            azSync(launchedTasks) { launchedTasks.add(deferred) }
            return null
        }

        val func = functions[expr.name]
        if (func != null) {
            if (func.isTask) {
                val scope = coroutineScope ?: error("task used outside of the interpreter's structured scope")
                return TaskHandle(scope.async(context = childState()) { executeFunction(func, args) })
            }
            // Wrap ref/out params in RefCells so mutations propagate back to the caller.
            if (func.refParams.isEmpty()) {
                return executeFunction(func, args)
            }
            val refCells = mutableMapOf<Int, RefCell>()
            val wrappedArgs = args.toMutableList()
            for (i in func.refParams) {
                if (i < wrappedArgs.size) {
                    val cell = RefCell(wrappedArgs[i])
                    refCells[i] = cell
                    wrappedArgs[i] = cell
                }
            }
            val result = executeFunction(func, wrappedArgs)
            // Propagate ref/out mutations back to the caller's variables. An
            // exclusive borrow of a field or an element writes that place.
            for ((i, cell) in refCells) {
                val argExpr = expr.args.getOrNull(i)
                if (argExpr is IrExpr.Var) {
                    assignVar(argExpr.name, cell.value)
                } else if (i in func.exclusiveParams && argExpr is IrExpr.Member) {
                    var owner = evalExpr(argExpr.target)
                    if (owner is Pointer) owner = owner.value
                    @Suppress("UNCHECKED_CAST")
                    val map = owner as? MutableMap<String, Any?>
                    if (map != null) map[unionSlotKey(map) ?: argExpr.name] = cell.value
                } else if (i in func.exclusiveParams && argExpr is IrExpr.Index) {
                    val owner = evalExpr(argExpr.target)
                    if (owner is MutableList<*>) {
                        @Suppress("UNCHECKED_CAST")
                        val list = owner as MutableList<Any?>
                        list[slot(evalExpr(argExpr.index), owner.size)] = cell.value
                    }
                }
            }
            return result
        }

        // Calling a lambda stored in a variable.
        val callee = lookupVar(expr.name)
        if (callee is Closure) return invokeClosure(callee, args)
        // Extern (`bridge`) function: resolve to a known implementation (e.g. C-math).
        val extern = externImplFor(expr.name)
        if (extern != null) return extern(args)
        error("Undefined function: ${expr.name}")
    }

    /** A child [ExecState] whose scopes are a snapshot of the current coroutine's. */
    /** A child [ExecState] whose scopes are a snapshot of the current coroutine's.
     *  Thread-local variables are re-evaluated from their initializers so each coroutine
     *  gets its own independent copy. */
    private suspend fun childState(): ExecState {
        val current = state()
        val child = ExecState(
            scopes = ArrayDeque(current.scopes.toList()),
            reactiveOwners = ArrayDeque(current.reactiveOwners.toList()),
        )
        // Re-evaluate thread-local initializers for the child coroutine (fresh copies).
        for ((name, init) in threadLocalInits) {
            child.threadLocals[name] = evalExpr(init)
        }
        return child
    }

    /** Runs a no-argument closure (a `task { … }` thunk) and returns its result. */
    private suspend fun invokeClosure(closure: Closure, args: List<Any?> = emptyList()): Any? {
        val st = state()
        val saved = st.scopes
        st.scopes = ArrayDeque(closure.capturedScopes)
        return try {
            executeFunction(IrFunction("__closure", closure.params, closure.returnType, closure.body), args)
        } finally { st.scopes = saved }
    }

    /**
     * [value] rendered as a value of [type]. Every integer is held as a
     * `Long`, so an unsigned one is read back at its own width: `ULong.MAX`
     * prints as 18446744073709551615, as the compiled targets print it.
     */
    private fun formatTyped(value: Any?, type: IrType): String {
        val declared = (type as? IrType.Nullable)?.inner ?: type
        if (value !is Long) return formatValue(value)
        val bits = when {
            declared is IrType.Integer && !declared.signed -> declared.bits
            declared == IrType.USize -> 64
            else -> return formatValue(value)
        }
        if (bits > 64) return formatValue(value)
        val unsigned = if (bits == 64) value.toULong() else value.toULong() and ((1UL shl bits) - 1UL)
        return unsigned.toString()
    }

    private fun formatValue(value: Any?): String = when (value) {
        null -> "null"
        is String -> value
        is Long -> value.toString()
        is Double -> value.toString()
        is Boolean -> value.toString()
        is AzoraChar -> value.toString()
        is Map<*, *> -> formatMapValue(value)
        else -> value.toString()
    }

    private fun formatMapValue(value: Map<*, *>): String {
        val internalType = value["__type"] as? String
        if (internalType == null || !isTupleStruct(internalType)) return value.toString()
        val fields = structs[internalType]?.fields
        val values = if (fields != null) {
            fields.map { field -> value[field.name] }
        } else {
            value.entries.filter { (key, _) -> key != "__type" }.map { (_, fieldValue) -> fieldValue }
        }
        return values.joinToString(", ", "${tupleTypeName(internalType)}(", ")", transform = ::formatStructuredValue)
    }

    private fun formatStructuredValue(value: Any?): String = when (value) {
        null -> "null"
        is String -> quoteValue(value)
        is AzoraChar -> quoteValue(value.toString())
        is Map<*, *> -> formatMapValue(value)
        else -> value.toString()
    }

    private fun quoteValue(value: String): String = buildString {
        append('"')
        for (char in value) {
            when (char) {
                '\\' -> append("\\\\")
                '"' -> append("\\\"")
                '\n' -> append("\\n")
                '\r' -> append("\\r")
                '\t' -> append("\\t")
                else -> append(char)
            }
        }
        append('"')
    }

    private fun tupleTypeName(internalName: String, visiting: Set<String> = emptySet()): String {
        if (internalName in visiting) return internalName
        val struct = structs[internalName] ?: return internalName
        val nextVisiting = visiting + internalName
        val qualifiedName = struct.namespace?.let { "$it::Tuple" } ?: "Tuple"
        return struct.fields.joinToString(", ", "$qualifiedName<", ">") { field ->
            sourceTypeName(field.type, nextVisiting)
        }
    }

    private fun isTupleStruct(name: String): Boolean =
        structs[name]?.fields?.let { fields ->
            fields.size >= 2 && fields.withIndex().all { (index, field) -> field.name == index.toString() }
        } == true

    private fun sourceTypeName(type: IrType, visiting: Set<String>): String = when (type) {
        is IrType.Named -> if (isTupleStruct(type.name)) tupleTypeName(type.name, visiting) else type.name
        else -> type.toString()
    }

    /** Returns an independent deep copy of [value] (for `.clone()`). */
    private fun deepCopy(value: Any?): Any? = when (value) {
        null -> null
        // Immutable scalars are safe to share.
        is Long, is Double, is Boolean, is AzoraChar, is String -> value
        is Closure -> {
            azSync(value.lifetime) { value.lifetime.references++ }
            Closure(value.params, value.body, value.capturedScopes, value.returnType, value.lifetime)
        }
        is MutableList<*> -> {
            @Suppress("UNCHECKED_CAST")
            val list = value as MutableList<Any?>
            list.mapTo(mutableListOf()) { deepCopy(it) }
        }
        is MutableMap<*, *> -> {
            // Structs and maps: copy entries with deep-copied values.
            @Suppress("UNCHECKED_CAST")
            val map = value as MutableMap<String, Any?>
            val copy = linkedMapOf<String, Any?>()
            for ((k, v) in map) copy[k] = deepCopy(v)
            copy
        }
        is Pointer -> {
            val copiedBuffer = value.buffer.map { deepCopy(it) }.toMutableList()
            Pointer(copiedBuffer, value.index)
        }
        else -> value
    }


    /** Control-flow signal raised by `return`/`break`/`continue`. */
    private sealed class ControlSignal
    private data class ReturnSignal(val value: Any?) : ControlSignal()
    /** `break`, optionally targeting a labeled loop ([label]). */
    private data class BreakSignal(val label: String?) : ControlSignal()
    /** `continue`, optionally targeting a labeled loop ([label]). */
    private data class ContinueSignal(val label: String?) : ControlSignal()

    /** A value thrown by `throw`, caught by `try`/`catch`. */
    private class AzoraThrownException(val value: Any?) : RuntimeException(value?.toString())

    /** Writes program output to [outputSink], or captures it for [interpret] to return. */
    private fun write(text: String) {
        val sink = outputSink
        if (sink != null) sink(text) else azSync(output) { output.append(text) }
    }

    /**
     * The position [index] names in a run of [size] elements, or a panic.
     *
     * The index is checked as the `Long` it is: narrowing it first would turn
     * `2^32 + 1` into `1` and read an element nobody asked for.
     */
    private fun slot(index: Any?, size: Int): Int {
        val at = index as Long
        if (at < 0 || at >= size) throw AzoraPanicException("index $at out of bounds for size $size")
        return at.toInt()
    }

    /** Unrecoverable runtime `panic` - propagates out of [interpret]. */
    private class AzoraPanicException(message: String) : RuntimeException("panic: $message")

    /** A lambda value capturing its definition environment. */
    private class Closure(
        val params: List<Pair<String, org.azora.lang.ir.IrType>>,
        val body: List<org.azora.lang.ir.IrStmt>,
        val capturedScopes: List<MutableMap<String, Any?>>,
        val returnType: IrType = IrType.Unit,
        val lifetime: ClosureLifetime = ClosureLifetime(mutableMapOf()),
    ) { var released: Boolean = false }

    private class ClosureLifetime(val captures: MutableMap<String, Any?>) { var references: Int = 1 }

    /** A structured child task. Its Deferred is parented to the interpreter root scope. */
    private class TaskHandle(val deferred: kotlinx.coroutines.Deferred<Any?>)

    /** A heap pointer - a mutable cell holding the pointee value. */
    private class Pointer(val buffer: MutableList<Any?>, val index: Int) {
        /**
         * A pointer to an empty buffer points at nothing - `alloc args` with no
         * arguments makes one - so reading it answers null rather than failing.
         * Writing through it still does, because that is a real mistake.
         */
        val value: Any? get() = buffer.getOrNull(index)
        fun setValue(v: Any?) { buffer[index] = v }

        override fun equals(other: Any?): Boolean =
            other is Pointer && other.buffer === buffer && other.index == index
        override fun hashCode(): Int = buffer.hashCode() * 31 + index
    }

    /** Wraps a value in a single-element Pointer buffer (or reuses a list directly). */
    private fun asPointer(value: Any?): Pointer =
        if (value is MutableList<*>) {
            @Suppress("UNCHECKED_CAST")
            Pointer(value as MutableList<Any?>, 0)
        } else {
            Pointer(mutableListOf(value), 0)
        }

    /** A mutable reference cell for `ref`/`out` parameters - auto-unwrapped by lookupVar/assignVar. */
    private class RefCell(var value: Any?)
}

/** Outcome of running a single `test` block via [IrInterpreter.runTests]. */
data class TestResult(val name: String, val passed: Boolean, val message: String?)

/**
 * A `Char` at run time: one Unicode code point. Kotlin's `Char` is a UTF-16
 * unit and cannot hold a character above U+FFFF.
 */
data class AzoraChar(val code: Int) {
    override fun toString(): String = CodePoints.toText(code)
}

/** [left] against [right] code point by code point, as UTF-8 bytes compare. */
private fun compareByCodePoint(left: String, right: String): Int {
    val a = CodePoints.of(left)
    val b = CodePoints.of(right)
    for (i in 0 until minOf(a.size, b.size)) {
        if (a[i] != b[i]) return a[i].compareTo(b[i])
    }
    return a.size.compareTo(b.size)
}
