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

package org.azora.lang.semantic

import org.azora.lang.CaseProbe
import org.azora.lang.frontend.Expr
import org.azora.lang.frontend.Program

/**
 * Result of the complete semantic analysis pipeline.
 *
 * @property program the CTCE-stabilized, type-checked AST
 * @property symbolTable the fully populated symbol table
 * @property effects the per-function effect classifications from [EffectChecker]
 * @property errors all errors and warnings collected across all semantic passes
 */
data class SemanticResult(
    val program: Program,
    val symbolTable: SymbolTable,
    val effects: List<EffectChecker.EffectInfo>,
    val errors: List<String>,
    val unresolvedSymbols: List<SemanticUnresolvedSymbol> = emptyList(),
    val redundantVariantQualifiers: List<SemanticRedundantVariantQualifier> = emptyList(),
    /**
     * Tuple shapes whose `Tuple` impl members were asked for before they were
     * specialized. Non-empty means analysis must run again once they are.
     */
    val tupleDemands: Set<List<org.azora.lang.frontend.TypeRef>> = emptySet(),
)

enum class SemanticSymbolNamespace { FUNCTION, VALUE }

/** Exact source occurrence retained by semantic name resolution for tooling. */
data class SemanticUnresolvedSymbol(
    val internalName: String,
    val sourceName: String,
    val namespace: SemanticSymbolNamespace,
    val line: Int,
    val column: Int,
    val length: Int,
    val renderedMessage: String,
    /**
     * How the program could have named what was meant: `Const::five` for a
     * bare `five` that a `scope Const` of the program declares.
     */
    val scopeAlternatives: List<String> = emptyList(),
)

/** A compiler-proven `Type.Case` occurrence whose expected type permits `.Case`. */
data class SemanticRedundantVariantQualifier(
    val qualifier: String,
    val variant: String,
    val line: Int,
    val column: Int,
    /** Source length of `Type.`; replacing this span with `.` retains the case. */
    val length: Int,
)

/**
 * Multi-pass semantic analysis pipeline.
 *
 * Orchestrates the following passes in order:
 *
 *   Pass 1 - [SymbolCollector]: Walk all declarations, register function
 *            signatures in the symbol table. No type resolution yet - just names.
 *
 *   Pass 2 - [SignatureAccessChecker]: Check signature-only access before
 *            compile-time evaluation can erase the original call sites.
 *
 *   Pass 3 - Fixed-point stabilization loop:
 *            ```
 *            repeat:
 *              run TypeResolver (type resolution + inference)
 *              run CtfeEvaluator (compile-time function execution)
 *              fold CTCE results back into AST
 *            until AST is stable (no changes) or max iterations reached
 *            ```
 *
 *   Pass 4 - [AllocDropAnalyzer]: With types fully resolved, analyze alloc/drop
 *            pairs, ownership, and liveness. Post-CTCE because generated code
 *            may introduce new allocations.
 *
 *   Pass 5 - [EffectChecker]: Validate effect annotations, purity, side-effect
 *            propagation. Post-CTCE because generated functions carry effects too.
 *
 * Key design decisions:
 *  - This pipeline consumes an AST with library dependencies already resolved
 *    by Compiler/StdlibInjector. It does not load modules or establish import
 *    visibility; direct callers must provide the declarations they need.
 *  - Separate "declaration semantic" (Pass 1) from "body semantic" (Pass 3).
 *    A function's signature is resolved before its body, so other code can
 *    depend on it without waiting for the body to be analyzed.
 *  - CTCE shares the compiler's type system - no separate evaluator types.
 *  - Fixed-point loop with max iterations prevents infinite metaprogramming.
 */
/**
 * @param maxCtfeIterations maximum number of CTCE fixed-point iterations before
 *   reporting a convergence failure (default: 100)
 */
class SemanticPipeline(
    private val maxCtfeIterations: Int = 100
) {

    /**
     * Runs the complete multi-pass semantic analysis on the given program.
     *
     * Executes all passes in order: top-level CTCE, symbol collection, signature
     * access checks, CTCE fixed-point loop with type resolution, alloc/drop analysis,
     * and effect checking.
     *
     * @param program the parsed AST (output of [Parser] and [AstValidator])
     * @return a [SemanticResult] containing the stabilized AST, symbol table,
     *   effect info, and any errors or warnings
     */
    fun analyze(
        program: Program,
        defines: Map<String, String> = emptyMap(),
        retainSemanticFacts: Boolean = false,
        /** The analyzed unit's own declarations; with them, what its members resolve to is recorded ([StabilityRecorder]). */
        userCode: UserCode? = null,
    ): SemanticResult {
        CaseProbe.current?.analyzingProgram(program)
        val table = SymbolTable()
        table.semanticFacts.enabled = retainSemanticFacts
        table.stability = StabilityRecorder(userCode)
        val allErrors = mutableListOf<String>()
        // CLI `-D NAME=VAL` overrides parsed to compile-time literals, merged into
        // the top-level constant pool so `config.az` flags are user-overridable.
        val defineExprs = defines.mapValues { (name, raw) ->
            val v = raw.trim()
            when {
                v == "true" -> Expr.BoolLiteral(true, 0, 0)
                v == "false" -> Expr.BoolLiteral(false, 0, 0)
                v.toIntOrNull() != null -> Expr.IntLiteral(v.toLong(), 0, 0)
                else -> Expr.StringLiteral(v, 0, 0)
            }
        }

        // ---------------------------------------------------------------
        // Pass 0: Top-Level CTCE
        // Resolve top-level inline constructs (inline if, deepinline, etc.)
        // BEFORE symbol collection. This flattens conditional function
        // declarations so SymbolCollector can see them.
        // ---------------------------------------------------------------
        // An implementation's target declares parameters; a type written
        // there would be a parameter hiding it (`impl Show for Box<Int>`).
        val targetErrors = ImplParameterAligner.typesWrittenAsParameters(program)
        if (targetErrors.isNotEmpty()) {
            allErrors.addAll(targetErrors)
            return SemanticResult(program, table, emptyList(), allErrors)
        }
        // An implementation written with its own parameter names is typed by
        // its pack's (`impl Box<U>` for `pack Box<T>`).
        var currentProgram = ImplParameterAligner.align(program)
        val topLevelCtfe = CtfeEvaluator(table)
        val topResult = topLevelCtfe.evaluateTopLevel(currentProgram)
        allErrors.addAll(topResult.errors)
        val topDoubleErrors = topResult.errors.filter { !it.startsWith("warning:") }
        if (topDoubleErrors.isNotEmpty()) {
            return SemanticResult(currentProgram, table, emptyList(), allErrors)
        }
        currentProgram = topResult.program
        // Top-level compile-time constants are folded out of the AST here (before
        // symbol collection). Preserve them so the fixed-point CTCE pass can make
        // them visible inside function bodies - this is what lets exported
        // `std.config` flags be read anywhere without an import.
        val topLevelConstants = topLevelCtfe.topLevelConstants + defineExprs

        // ---------------------------------------------------------------
        // Pass 1: Symbol Collection
        // Walk all declarations, register names. Don't resolve types yet.
        // This lets forward references work.
        // ---------------------------------------------------------------
        val collectErrors = SymbolCollector().collect(currentProgram, table)
        allErrors.addAll(collectErrors)
        if (collectErrors.isNotEmpty()) {
            return SemanticResult(currentProgram, table, emptyList(), allErrors)
        }

        // ---------------------------------------------------------------
        // Pass 2: Signature-Only Access
        // A `@SignatureOnly` function may not be reached from a body whose
        // decorator is `@DeclaresAccess`. Checked here rather than with the
        // later passes: such a function is usually `inline`, and once the loop
        // below has folded its body into the caller there is no call to refuse.
        // ---------------------------------------------------------------
        val accessErrors = SignatureAccessChecker.check(currentProgram)
        allErrors.addAll(accessErrors)
        if (accessErrors.isNotEmpty()) {
            return SemanticResult(currentProgram, table, emptyList(), allErrors)
        }

        // ---------------------------------------------------------------
        // Pass 3: Fixed-Point CTCE Loop
        //
        //   repeat:
        //     run CTCE on anything that's ready
        //     fold results back into AST
        //     run type resolution on the cleaned AST
        //   until AST is stable (no new changes)
        //
        // CTCE runs first so that `inline fin` and `inline if` are
        // resolved before TypeResolver sees them. This matches the
        // approach: compile-time constructs are evaluated first, then
        // the resulting code is type-checked.
        //
        // Max iterations prevent infinite metaprogramming loops.
        // ---------------------------------------------------------------
        var iteration = 0

        while (iteration < maxCtfeIterations) {
            iteration++

            // CTCE - evaluate compile-time expressions and fold into AST
            val ctfeResult = CtfeEvaluator(table)
                .apply { seedConstants = topLevelConstants; seedConstantTypes = topLevelCtfe.topLevelConstantTypes }
                .evaluate(currentProgram)
            allErrors.addAll(ctfeResult.errors)
            val ctfeDoubleErrors = ctfeResult.errors.filter { !it.startsWith("warning:") }
            if (ctfeDoubleErrors.isNotEmpty()) {
                return SemanticResult(currentProgram, table, emptyList(), allErrors)
            }

            currentProgram = ctfeResult.program

            // If AST didn't change, we've reached a fixed point - done
            if (!ctfeResult.changed) break
        }

        // Type Resolution + Inference (on the CTCE-stabilized AST)
        val typeResolver = TypeResolver(table)
        val typeErrors = typeResolver.resolve(currentProgram)
        if (typeResolver.tupleDemands.isNotEmpty()) {
            // Nothing past this point can be trusted until the shapes exist.
            return SemanticResult(
                currentProgram, table, emptyList(), allErrors + typeErrors,
                tupleDemands = typeResolver.tupleDemands.toSet(),
            )
        }
        // Every written generic type and generic call against its declared
        // bounds; reported with the resolver's own findings, which it adds to.
        val boundErrors = BoundChecker.check(currentProgram, table)
        if (typeErrors.isNotEmpty() || boundErrors.isNotEmpty()) {
            allErrors.addAll(typeErrors)
            allErrors.addAll(boundErrors.filter { it !in typeErrors })
            return SemanticResult(
                currentProgram,
                table,
                emptyList(),
                allErrors,
                unresolvedSymbols = typeResolver.unresolvedSymbols,
                redundantVariantQualifiers = typeResolver.redundantVariantQualifiers,
            )
        }

        if (iteration >= maxCtfeIterations) {
            allErrors.add("CTCE stabilization did not converge after $maxCtfeIterations iterations")
            return SemanticResult(currentProgram, table, emptyList(), allErrors)
        }

        // ---------------------------------------------------------------
        // Pass 4: Alloc / Drop Analysis
        // With types fully resolved (post-CTCE), analyze ownership and
        // liveness. CTCE-generated code may introduce new allocations.
        // ---------------------------------------------------------------
        val allocErrors = AllocDropAnalyzer().analyze(currentProgram)
        allErrors.addAll(allocErrors)

        // ---------------------------------------------------------------
        // Pass 5: Effect Checking
        // Validate effect annotations and purity. Post-CTCE because
        // generated functions carry effects too.
        // ---------------------------------------------------------------
        val effectResult = EffectChecker().check(currentProgram)
        allErrors.addAll(effectResult.errors)

        return SemanticResult(
            currentProgram,
            table,
            effectResult.effects,
            allErrors,
            redundantVariantQualifiers = typeResolver.redundantVariantQualifiers,
        )
    }
}
