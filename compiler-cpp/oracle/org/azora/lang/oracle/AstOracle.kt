/* Copyright 2026 AzoraLabs. Licensed under the Apache License, Version 2.0. */
package org.azora.lang.oracle

import org.azora.lang.CompilationResult
import org.azora.lang.Compiler
import org.azora.lang.FrontendProbe
import org.azora.lang.LibrarySource
import org.azora.lang.PackageBuild
import org.azora.lang.backend.IrInterpreter
import org.azora.lang.backend.LlvmCodegen
import org.azora.lang.backend.WasmAssembler
import org.azora.lang.backend.WasmAssemblyError
import org.azora.lang.backend.WasmCodegen
import org.azora.lang.backend.WasmHost
import org.azora.lang.diagnostics.AnalysisRequest
import org.azora.lang.diagnostics.AnalysisSnapshot
import org.azora.lang.diagnostics.DiagnosticRenderer
import org.azora.lang.diagnostics.PositionEncoding
import org.azora.lang.diagnostics.SourceId
import org.azora.lang.diagnostics.SourcePosition
import org.azora.lang.diagnostics.SourceSpan
import org.azora.lang.diagnostics.SourceUnit
import org.azora.lang.diagnostics.StringLineIndex
import org.azora.lang.frontend.TokenType
import org.azora.lang.backend.LlvmUnits
import org.azora.lang.backend.TestResult
import org.azora.lang.frontend.InferredSites
import org.azora.lang.ir.IrProgram
import org.azora.lang.frontend.AstValidator
import org.azora.lang.frontend.Lexer
import org.azora.lang.frontend.MacroExpander
import org.azora.lang.frontend.Parser
import org.azora.lang.frontend.Program
import org.azora.lang.frontend.TopLevel
import org.azora.lang.frontend.TypeRef
import org.azora.lang.frontend.dumpTree
import org.azora.lang.semantic.BoundChecker
import org.azora.lang.semantic.CtfeEvaluator
import org.azora.lang.semantic.EffectChecker
import org.azora.lang.semantic.ImplParameterAligner
import org.azora.lang.semantic.SemanticPipeline
import org.azora.lang.semantic.SemanticRedundantVariantQualifier
import org.azora.lang.semantic.SemanticResult
import org.azora.lang.semantic.SemanticUnresolvedSymbol
import org.azora.lang.semantic.SignatureAccessChecker
import org.azora.lang.semantic.SymbolCollector
import org.azora.lang.semantic.SymbolTable
import org.azora.lang.semantic.TypeResolver
import org.azora.lang.stdlib.StdSurface
import org.azora.lang.stdlib.StdlibInjector
import org.azora.lang.stdlib.TypeAccessValidation
import org.azora.lang.stdlib.UnresolvedContractAccess
import java.io.File
import java.lang.reflect.Modifier
import kotlin.test.Test

/**
 * The Kotlin side of the C++ port's differential checks (CPP_PORT_PLAN.md §8).
 *
 * Does nothing unless `AZORA_ORACLE_JOB` names a job file. A job is a list of
 * commands, one per line, which `azora __parse-job` runs the same way:
 *
 *     reset                      forget fragment macros, set InferredSites to 0
 *     chars <file>               write base/char_tables.cpp (the JVM's answers)
 *     std <root> <outDir>        parse every std file in path order, one shared
 *                                compile-time environment (AzStdlib.parse)
 *     libraries <list>           parse each file with one shared copy of the std
 *                                environment; fragment macros accumulate
 *                                (StdlibInjector.create)
 *     entries <list>             parse each file with a fresh copy of the std
 *                                environment, as a compilation's entry is; the
 *                                fragment macros are restored after each file
 *     lex <list>                 write each file's token list
 *     assemble <list>            assemble each module of each `.wat` file (WasmAssembler;
 *                                a `;;;;` line separates two), with and without names
 *     stage parse|macros|validate
 *                                what std/libraries/entries dump from here on: the
 *                                parsed program (default), that program after
 *                                MacroExpander.expand, or the expanded program's
 *                                AstValidator errors (no library decorators known)
 *     stage tree                 ... or the parsed program's dumpTree()
 *     stage surface              each file's StdSurface listing and contradictions, the
 *                                file alone; for `std`, of all its files, in surface.ast
 *     stage dumps                for `compile`: what `azora compile ast|ir` print, the
 *                                analyzed program's dumpTree() and the IR's prettyPrint()
 *     stage strict               for `compile`: a compile with warnings as errors - its
 *                                errors, or `ok`
 *     stage inject               ... or the library checks and the injected program
 *                                ([InjectStage]) with the current injector
 *     injector std               the standard injector (StdlibInjector.create())
 *     injector libraries <list>  an injector with the list's inputs as library sources
 *                                (module-path check off: the paths are absolute)
 *     compile <list>             Compiler(<injector sources>).compile(source) up to
 *                                the first SemanticPipeline.analyze: the program it
 *                                is handed, or the Failure's errors
 *
 * A list file holds `<input>\t<output>` per line. Each output is the generic
 * reflective dump of the result ([Dump]), or `(Failure <Exception> "message")`.
 * Parse time, excluding reading and dump writing, is printed per command.
 */
class AstOracle {
    @Test
    fun runJob() {
        val job = System.getenv("AZORA_ORACLE_JOB") ?: return
        val repeat = System.getenv("AZORA_ORACLE_REPEAT")?.toIntOrNull() ?: 1
        val lines = File(job).readLines().map { it.trim() }.filter { it.isNotEmpty() && !it.startsWith("#") }
        for (round in 1..repeat) {
            val runner = JobRunner(writeOutputs = round == 1)
            for (line in lines) runner.run(line)
            println("oracle round $round: parse ${"%.3f".format(runner.parseSeconds)} s")
        }
    }
}

private class JobRunner(private val writeOutputs: Boolean) {
    var parseSeconds = 0.0

    private var stdLists: MutableMap<String, List<String>> = mutableMapOf()
    private var stdEnums: MutableMap<String, List<String>> = mutableMapOf()
    private var stdListScopes: MutableMap<String, String> = mutableMapOf()
    private var stage = "parse"
    private var injectorSources: List<LibrarySource>? = null
    private val injector: StdlibInjector by lazy { StdlibInjector.create(injectorSources.orEmpty()) }

    /** What a std/libraries/entries command dumps for [program], for the current [stage]. */
    private fun staged(program: Program): Any = when (stage) {
        "parse" -> program
        "macros" -> MacroExpander.expand(program)
        "tree" -> LlvmText(program.dumpTree())
        "validate" -> AstValidator(emptyMap()).validate(MacroExpander.expand(program))
        "inject" -> injector.let { libraries ->
            InjectStage(
                unusable = libraries.unusableLibraries(program),
                imports = libraries.validateImports(program),
                cycles = libraries.validateModuleCycles(program),
                contracts = libraries.unresolvedContracts(program),
                typeAccess = libraries.validateTypeAccess(program),
                implPacks = libraries.validateImplPackDeclarations(program),
                privateAccess = libraries.validatePrivateAccess(program),
                injected = libraries.inject(program),
            )
        }
        else -> error("unknown stage '$stage'")
    }

    fun run(line: String) {
        val words = line.split(Regex("\\s+"))
        when (words[0]) {
            "reset" -> {
                Parser.resetFragmentMacros()
                setInferredSites(0)
            }
            "chars" -> if (writeOutputs) File(words[1]).also { it.parentFile.mkdirs() }.writeText(CharTables.generate())
            "std" -> std(File(words[1]), File(words[2]))
            "libraries" -> libraries(readList(words[1]))
            "entries" -> entries(readList(words[1]))
            "lex" -> lex(readList(words[1]))
            "assemble" -> assemble(readList(words[1]))
            "compile" -> compile(readList(words[1]))
            "stage" -> stage = words[1]
            "injector" -> {
                check(injectorSources == null) { "one injector per job" }
                injectorSources = when (words[1]) {
                    "std" -> emptyList()
                    // Absolute paths cannot spell a package's module, so the path check is off,
                    // as for an editor's snapshot (checkFileMatchesModule is covered by stage parse
                    // runs with it on).
                    "libraries" -> readList(words[2]).map { (input, _) ->
                        LibrarySource(input.path, input.readText(), validateModulePath = false)
                    }
                    else -> error("unknown injector '${words[1]}'")
                }
            }
            else -> error("unknown oracle command '${words[0]}'")
        }
    }

    private fun readList(path: String): List<Pair<File, File>> = File(path).readLines()
        .filter { it.isNotBlank() }
        .map { it.split('\t').let { parts -> File(parts[0]) to File(parts[1]) } }

    /** AzStdlib.parse: every file in path order, one environment rebuilt from empty. */
    private fun std(root: File, out: File) {
        val files = root.walkTopDown()
            .filter { it.isFile && it.extension == "az" }
            .map { it.relativeTo(root).path.replace('\\', '/') to it }
            .sortedBy { it.first }
            .toList()
        stdLists = mutableMapOf()
        stdEnums = mutableMapOf()
        stdListScopes = mutableMapOf()
        if (stage == "surface") {
            write(File(out, "surface.ast"), timed { surface(files.map { (relative, file) -> StdSurface.Source(relative, file.readText()) }) })
            return
        }
        for ((relative, file) in files) {
            val source = file.readText()
            val result = timed { staged(Parser(Lexer(source).tokenize(), stdLists, stdEnums, typeListScope = stdListScopes).parse()) }
            write(File(out, "$relative.ast"), result)
        }
    }

    private fun surface(sources: List<StdSurface.Source>): Any =
        LlvmText(StdSurface.render(sources) + "\n=== contradictions\n" + StdSurface.contradictions(sources).joinToString("\n"))

    /** Each file's stable surface, the file alone. */
    private fun surfaces(files: List<Pair<File, File>>) {
        for ((input, output) in files) {
            val source = input.readText()
            val saved = FragmentMacros.snapshot()
            val result = timed { surface(listOf(StdSurface.Source(input.name, source))) }
            FragmentMacros.restore(saved)
            write(output, result)
        }
    }

    /** StdlibInjector.create: one shared copy of the std environment for every library. */
    private fun libraries(files: List<Pair<File, File>>) {
        if (stage == "surface") return surfaces(files)
        val lists = stdLists.toMutableMap()
        val enums = stdEnums.toMutableMap()
        val scopes = stdListScopes.toMutableMap()
        for ((input, output) in files) {
            val source = input.readText()
            val result = timed { staged(Parser(Lexer(source).tokenize(), lists, enums, typeListScope = scopes).parse()) }
            write(output, result)
        }
    }

    /** Compiler.compile's entry parse: a fresh copy of the std environment per file. */
    private fun entries(files: List<Pair<File, File>>) {
        if (stage == "surface") return surfaces(files)
        for ((input, output) in files) {
            val source = input.readText()
            val saved = FragmentMacros.snapshot()
            val result = timed {
                staged(
                    Parser(
                        Lexer(source).tokenize(),
                        stdLists.toMutableMap(),
                        stdEnums.toMutableMap(),
                        typeListScope = stdListScopes.toMutableMap(),
                    ).parse(),
                )
            }
            FragmentMacros.restore(saved)
            write(output, result)
        }
    }

    /**
     * Compiler.compile up to the first semantic analysis: the program it is
     * handed (FrontendProbe), or the Failure's errors when the front half stops.
     * The libraries are the job's injector sources.
     */
    private fun compile(files: List<Pair<File, File>>) {
        val compiler = Compiler(injectorSources.orEmpty())
        for ((input, output) in files) {
            val source = input.readText()
            if (stage == "interface") {
                // PackageBuild (release, 16 parts, every library a package) on a fresh in-memory
                // store: the first build makes the interface, the second is built on it; then
                // the same for `<entry>.edited` when it exists.
                val edited = File(input.path + ".edited").takeIf { it.isFile }?.readText()
                val result = timed { LlvmText(InterfaceRun(injectorSources.orEmpty()).run(source, edited)) }
                write(output, result)
                continue
            }
            if (stage == "compile") {
                // The whole of Compiler.compile (release): its errors, or its warnings, the LLVM
                // target's error and the module text.
                val result = timed {
                    when (val compiled = compiler.compile(source)) {
                        is CompilationResult.Failure -> compiled.errors
                        is CompilationResult.Success ->
                            LlvmText(Dump.of(CompileStage(compiled.warnings, compiled.backendErrors["llvm"])) + "\n" + compiled.llvm)
                    }
                }
                write(output, result)
                continue
            }
            if (stage == "strict") {
                val result = timed {
                    when (val compiled = compiler.compile(source, warningsAsErrors = true)) {
                        is CompilationResult.Failure -> compiled.errors
                        is CompilationResult.Success -> LlvmText("ok")
                    }
                }
                write(output, result)
                continue
            }
            if (stage == "dumps") {
                // What `azora compile ast` and `ir` print (release and debug), and the optimized
                // IR of the functions and packs the entry itself declares (`--file-only`).
                val result = timed {
                    when (val compiled = compiler.compile(source)) {
                        is CompilationResult.Failure -> compiled.errors
                        is CompilationResult.Success -> {
                            val own = Parser(Lexer(source).tokenize()).parse().items.mapNotNull { item ->
                                when (item) {
                                    is TopLevel.Func -> item.decl.name
                                    is TopLevel.Pack -> item.name
                                    else -> null
                                }
                            }.toSet()
                            LlvmText(
                                compiled.ast.dumpTree() + "\n=== ir\n" + compiled.ir.prettyPrint() +
                                    "\n=== optimized\n" + compiled.optimizedIr.prettyPrint() +
                                    "\n=== own\n" + (if (own.isEmpty()) "" else compiled.optimizedIr.prettyPrint(own)),
                            )
                        }
                    }
                }
                write(output, result)
                continue
            }
            if (stage == "analyze") {
                // Compiler.analyze on the file alone: the protocol line (as the native CLI prints
                // it), then each identifier's hover, definition and completions where any is known.
                val result = timed {
                    val unit = SourceUnit(SourceId(input.path), input.path, input.path, source)
                    val snapshot = compiler.analyze(AnalysisRequest(listOf(unit), setOf(unit.id)))
                    LlvmText(AnalysisText(snapshot).render(unit))
                }
                write(output, result)
                continue
            }
            if (stage == "interpret") {
                // Compiler.compile on through IR generation (release), stopped by the afterIr
                // probe before any backend runs; then IrInterpreter on the IR `azora run` and
                // `azora test` interpret.
                val result = timed {
                    FrontendProbe.afterIr = { ir, optimized -> throw IrProbeStop(ir, optimized) }
                    try {
                        when (val compiled = compiler.compile(source)) {
                            is CompilationResult.Failure -> compiled.errors
                            is CompilationResult.Success -> error("the IR probe did not run")
                        }
                    } catch (stop: IrProbeStop) {
                        FrontendProbe.afterIr = null
                        LlvmText(InterpretRun.render(stop.ir))
                    } finally {
                        FrontendProbe.afterIr = null
                    }
                }
                write(output, result)
                continue
            }
            if (stage == "ir" || stage == "llvm" || stage == "llvm-units" || stage == "wasm") {
                // Compiler.compile on through IR generation and optimization (release), stopped by the
                // inert afterIr probe before any backend runs.
                val result = timed {
                    FrontendProbe.afterIr = { ir, optimized -> throw IrProbeStop(ir, optimized) }
                    try {
                        when (val compiled = compiler.compile(source)) {
                            is CompilationResult.Failure -> compiled.errors
                            is CompilationResult.Success -> error("the IR probe did not run")
                        }
                    } catch (stop: IrProbeStop) {
                        if (stage == "ir") {
                            IrStage(stop.ir, stop.optimizedIr)
                        } else if (stage == "wasm") {
                            wasmTarget(stop.optimizedIr)
                        } else {
                            // The backend as Compiler.compile runs it for a program with no
                            // exports and no package interface; it reports an
                            // IllegalStateException as that target's error.
                            try {
                                val llvm = LlvmCodegen().generate(stop.optimizedIr)
                                // The parts a 16-part build writes, each under its file name.
                                if (stage == "llvm-units") LlvmText(LlvmUnits.split(llvm, 16).joinToString("") { "=== ${it.name}\n${it.text}" })
                                else LlvmText(llvm)
                            } catch (e: IllegalStateException) {
                                LlvmError(e.message ?: "unsupported operation")
                            }
                        }
                    } finally {
                        FrontendProbe.afterIr = null
                    }
                }
                write(output, result)
                continue
            }
            val result = timed {
                FrontendProbe.beforeSemantic = { throw ProbeStop(it) }
                try {
                    when (val compiled = compiler.compile(source)) {
                        is CompilationResult.Failure -> compiled.errors
                        is CompilationResult.Success -> error("the front-half probe did not run")
                    }
                } catch (stop: ProbeStop) {
                    FrontendProbe.beforeSemantic = null
                    when {
                        stage == "semantic-all" -> Analyzed.of(SemanticPipeline().analyze(stop.program))
                        stage.startsWith("semantic-") -> SemanticStages.run(stop.program, stage)
                        else -> stop.program
                    }
                } finally {
                    FrontendProbe.beforeSemantic = null
                }
            }
            write(output, result)
        }
    }

    /**
     * The WebAssembly target's output for [ir]: the text, the JavaScript host
     * beside it, and the binary module in hexadecimal - or the target's error.
     */
    private fun wasmTarget(ir: IrProgram): Any {
        val wat = try {
            WasmCodegen().generate(ir)
        } catch (e: IllegalStateException) {
            return WasmError(e.message ?: "unsupported operation")
        }
        return LlvmText("$wat\n=== host\n${WasmHost.glueFor(wat)}\n=== binary\n${wasmBinary(wat)}")
    }

    /** The binary module [wat] assembles to, in hexadecimal, or why it does not. */
    private fun wasmBinary(wat: String, names: Boolean = true): String = try {
        WasmAssembler.assemble(wat, names).joinToString("") { "%02x".format(it) }.chunked(96).joinToString("\n")
    } catch (e: WasmAssemblyError) {
        "the WebAssembly text did not assemble: ${e.message}"
    }

    private fun assemble(files: List<Pair<File, File>>) {
        for ((input, output) in files) {
            val modules = input.readText().split("\n;;;;\n")
            write(output, timed { LlvmText(modules.joinToString("\n") { wasmBinary(it) + "\n" + wasmBinary(it, names = false) }) })
        }
    }

    private fun lex(files: List<Pair<File, File>>) {
        for ((input, output) in files) {
            val source = input.readText()
            write(output, timed { Lexer(source).tokenize() })
        }
    }

    private fun timed(block: () -> Any): Any {
        val start = System.nanoTime()
        val result = try {
            block()
        } catch (e: Exception) {
            Failure(e.javaClass.simpleName, e.message ?: "null")
        } catch (e: StackOverflowError) {
            Failure("StackOverflowError", "")
        }
        parseSeconds += (System.nanoTime() - start) / 1e9
        return result
    }

    private fun write(file: File, result: Any) {
        if (!writeOutputs) return
        file.parentFile.mkdirs()
        val text = if (result is Failure) {
            "(Failure ${result.kind} ${Dump.quote(result.message)})\n"
        } else if (result is LlvmText) {
            result.text + "\n"
        } else if (result is LlvmError) {
            "(LlvmError ${Dump.quote(result.message)})\n"
        } else if (result is WasmError) {
            "(WasmError ${Dump.quote(result.message)})\n"
        } else {
            Dump.of(result) + "\n"
        }
        file.writeText(text)
    }

    private fun setInferredSites(value: Int) {
        val field = InferredSites::class.java.getDeclaredField("last")
        field.isAccessible = true
        field.setInt(InferredSites, value)
    }
}

private class Failure(val kind: String, val message: String)

/** What the `llvm` stage writes: the module text as it is, or the backend's error. */
/**
 * The `interface` stage: two PackageBuild builds of one program on an
 * in-memory store, then two of its edited text when there is one. Each
 * build's errors, or its notes, link and prepare lists and parts; then every
 * file the store holds, in path order.
 */
private class InterfaceRun(private val libraries: List<LibrarySource>) {
    private val files = java.util.TreeMap<String, String>()
    private val store = object : PackageBuild.Store {
        override fun read(path: String): String? = files[path]
        override fun write(path: String, text: String) { files[path] = text }
        override fun list(directory: String): List<String> {
            val prefix = if (directory.isEmpty()) "" else "$directory/"
            return files.keys.filter { it.startsWith(prefix) }.map { it.removePrefix(prefix).substringBefore('/') }.distinct().sorted()
        }
        override fun remove(path: String) { files.keys.removeIf { it == path || it.startsWith("$path/") } }
    }

    fun run(source: String, edited: String?): String {
        val build = PackageBuild(store, "oracle") { true }
        val out = StringBuilder()
        for (round in 1..(if (edited != null) 4 else 2)) {
            out.append("=== build ").append(round).append('\n')
            val (outcome, failure) = build.compile(if (round <= 2) source else edited!!, libraries, 16, emptyMap(), release = true)
            if (outcome == null) {
                for (error in failure?.errors.orEmpty()) out.append("error ").append(error).append('\n')
                continue
            }
            for (note in outcome.notes) out.append("note ").append(note).append('\n')
            for (path in outcome.link) out.append("link ").append(path).append('\n')
            for (path in outcome.prepare) out.append("prepare ").append(path).append('\n')
            for (part in outcome.parts) out.append("--- part ").append(part.name).append('\n').append(part.text).append('\n')
        }
        for ((path, text) in files) out.append("=== file ").append(path).append('\n').append(text).append('\n')
        return out.toString()
    }
}

/**
 * The `interpret` stage's text: what IrInterpreter.interpret wrote, then how
 * the run ended (`azora run` reports `message ?: toString()`); then, for a
 * program with tests, each IrInterpreter.runTests result. Each run gets a
 * thread of its own and at most [RUN_SECONDS]; a run still going then is left
 * behind and reported as a timeout.
 */
internal object InterpretRun {
    private const val RUN_SECONDS = 20L

    fun render(ir: IrProgram, arguments: List<String> = emptyList()): String {
        val out = StringBuilder()
        val written = StringBuilder()
        val ended = bounded {
            val interpreter = IrInterpreter()
            interpreter.programArgs = arguments
            interpreter.outputSink = { text -> synchronized(written) { written.append(text) } }
            interpreter.interpret(ir)
        }
        out.append("=== output\n").append(synchronized(written) { written.toString() }).append('\n').append(ended)
        if (ir.tests.isNotEmpty()) {
            val results = mutableListOf<TestResult>()
            val tested = bounded { results.addAll(IrInterpreter().runTests(ir)) }
            out.append("=== tests\n")
            for (result in results) {
                out.append(if (result.passed) "pass " else "fail ").append(result.name)
                if (result.message != null) out.append(": ").append(result.message)
                out.append('\n')
            }
            out.append(tested)
        }
        return out.toString()
    }

    /** Nothing when [block] returns; otherwise what ended it. */
    private fun bounded(block: () -> Unit): String {
        var ended = ""
        val thread = Thread {
            ended = try {
                block()
                ""
            } catch (failure: Throwable) {
                "=== failure ${failure.javaClass.name}\n${failure.message ?: failure.toString()}\n"
            }
        }
        thread.isDaemon = true
        thread.start()
        thread.join(RUN_SECONDS * 1000)
        return if (thread.isAlive) "=== timeout\n" else ended
    }
}

private class LlvmText(val text: String)
private class LlvmError(val message: String)
private class WasmError(val message: String)

/** The `analyze` stage's text: the native CLI's protocol line, then the queries at each identifier. */
internal class AnalysisText(private val snapshot: AnalysisSnapshot) {
    private fun json(value: String): String = buildString {
        append('"')
        for (character in value) when (character) {
            '"' -> append("\\\"")
            '\\' -> append("\\\\")
            '\n' -> append("\\n")
            '\r' -> append("\\r")
            '\t' -> append("\\t")
            else -> if (character.code < 32) append("\\u${character.code.toString(16).padStart(4, '0')}") else append(character)
        }
        append('"')
    }

    private fun located(span: SourceSpan): String {
        val index = snapshot.sources.units[span.source]?.let { StringLineIndex(it.text) }
        val start = index?.position(span.start, PositionEncoding.UTF8)
        val end = index?.position(span.endExclusive, PositionEncoding.UTF8)
        return "\"start\":${span.start.value},\"end\":${span.endExclusive.value}," +
            "\"startLine\":${start?.line ?: 0},\"startByte\":${start?.character ?: 0},\"endLine\":${end?.line ?: 0},\"endByte\":${end?.character ?: 0}"
    }

    private fun range(span: SourceSpan): String = "{\"source\":${json(span.source.value)},${located(span)}}"

    fun render(unit: SourceUnit): String = (protocol() + queries(unit) + facts()).removeSuffix("\n")

    /** The protocol line, as the native CLI prints it. */
    fun protocol(): String {
        val diagnostics = snapshot.diagnostics.joinToString(",") { diagnostic ->
            val span = diagnostic.primary.span
            "{\"code\":${json(diagnostic.code.value)},\"severity\":${json(diagnostic.severity.name.lowercase())}," +
                "\"message\":${json(DiagnosticRenderer.summary(diagnostic))},\"source\":${json(span.source.value)},${located(span)}}"
        }
        return "{\"protocol\":1,\"version\":0,\"snapshot\":${json(snapshot.id.value)},\"completeness\":" +
            "${json(snapshot.completeness.name.lowercase())},\"diagnostics\":[$diagnostics]}\n"
    }

    /** The hover, definition and completions at each identifier of [unit] where any is known. */
    fun queries(unit: SourceUnit): String {
        val out = StringBuilder()
        val tokens = try { Lexer(unit.text).tokenize() } catch (_: Exception) { emptyList() }
        val lines = StringLineIndex(unit.text)
        val facts = snapshot.semanticFacts
        for (token in tokens) {
            if (token.type != TokenType.IDENTIFIER || token.line < 1 || token.column < 1) continue
            val offset = lines.offset(SourcePosition(token.line - 1, token.column - 1)) ?: continue
            val hover = facts.hover(unit.id, offset)?.let {
                "{\"range\":${range(it.span)},\"name\":${it.name?.let(::json) ?: "null"},\"type\":${json(it.type)}}"
            } ?: "null"
            val definition = facts.definition(unit.id, offset)?.let(::range) ?: "null"
            val complete = facts.complete(unit.id, offset, "").joinToString(",", "[", "]") {
                "{\"name\":${json(it.name)},\"kind\":${json(it.kind)},\"type\":${json(it.type)},\"definition\":${it.declaration?.let(::range) ?: "null"}}"
            }
            if (hover == "null" && definition == "null" && complete == "[]") continue
            out.append("${token.line}:${token.column} {\"hover\":$hover,\"definition\":$definition,\"complete\":$complete}\n")
        }
        return out.toString()
    }

    /** Every fact, in the order recorded: the queries read only some of them. */
    fun facts(): String {
        val facts = snapshot.semanticFacts
        val out = StringBuilder()
        for ((id, symbol) in facts.symbols) {
            out.append("symbol ${json(id)} ${json(symbol.name)} ${json(symbol.kind)} ${json(symbol.type)} ${symbol.declaration?.let(::range) ?: "null"}\n")
        }
        for (occurrence in facts.occurrences) {
            out.append("occurrence ${range(occurrence.span)} ${occurrence.type?.let(::json) ?: "null"} ${occurrence.symbol?.let(::json) ?: "null"} " +
                "${occurrence.visible.joinToString(",", "[", "]") { json(it) }} ${occurrence.members.joinToString(",", "[", "]") { json(it) }}\n")
        }
        return out.toString()
    }
}

/** What the `compile` stage writes before the module text. */
private data class CompileStage(val warnings: List<String>, val llvmError: String?)

/** What `compile` dumps at a stage-5 compare point: the errors so far, then the program. */
private data class SemanticStage(val errors: List<String>, val program: Program)

/**
 * What `compile` dumps after type resolution and the bound check (5.5): the errors so far,
 * the program as the resolver left it, and what the resolver hands its callers.
 */
private data class TypesStage(
    val errors: List<String>,
    val program: Program,
    val tupleDemands: List<List<TypeRef>>,
    val unresolvedSymbols: List<SemanticUnresolvedSymbol>,
    val redundantVariantQualifiers: List<SemanticRedundantVariantQualifier>,
)

/** What `compile` dumps for the whole SemanticPipeline.analyze (5.6): its SemanticResult but the table. */
private data class Analyzed(
    val program: Program,
    val effects: List<EffectChecker.EffectInfo>,
    val errors: List<String>,
    val unresolvedSymbols: List<SemanticUnresolvedSymbol>,
    val redundantVariantQualifiers: List<SemanticRedundantVariantQualifier>,
    val tupleDemands: List<List<TypeRef>>,
) {
    companion object {
        fun of(r: SemanticResult) = Analyzed(
            r.program, r.effects, r.errors, r.unresolvedSymbols, r.redundantVariantQualifiers, r.tupleDemands.toList(),
        )
    }
}

/** What `compile` dumps after symbol collection: the errors so far, then the table. */
private data class CollectStage(val errors: List<String>, val table: TableDump)

/** The SymbolTable's state, field by field (read by reflection; the table is no data class). */
private data class TableDump(
    val functions: Any?,
    val scopes: Any?,
    val structs: Any?,
    val enums: Any?,
    val methods: Any?,
    val specs: Any?,
    val conformances: Any?,
    val slots: Any?,
    val aliasMap: Any?,
    val enumValues: Any?,
    val fails: Any?,
    val universalInfix: Any?,
    val aliases: Any?,
) {
    companion object {
        fun of(table: SymbolTable): TableDump {
            fun field(name: String): Any? =
                SymbolTable::class.java.getDeclaredField(name).also { it.isAccessible = true }.get(table)
            return TableDump(
                field("functions"), field("scopes"), field("structs"), field("enums"), field("methods"),
                field("specs"), field("conformances"), field("slots"), field("aliasMap"), field("enumValues"),
                field("fails"), field("universalInfix"), field("aliases"),
            )
        }
    }
}

/**
 * SemanticPipeline.analyze run up to one of stage 5's compare points (CPP_PORT_PLAN.md §9),
 * pass for pass as the pipeline runs them, returning where the pipeline returns. Kept in
 * step with SemanticPipeline.kt (PORTED.txt tracks its hash).
 */
private object SemanticStages {
    fun run(program: Program, stage: String): Any {
        val table = SymbolTable()
        val allErrors = mutableListOf<String>()
        val targetErrors = ImplParameterAligner.typesWrittenAsParameters(program)
        if (targetErrors.isNotEmpty()) {
            allErrors.addAll(targetErrors)
            return SemanticStage(allErrors, program)
        }
        var currentProgram = ImplParameterAligner.align(program)
        val topLevelCtfe = CtfeEvaluator(table)
        val topResult = topLevelCtfe.evaluateTopLevel(currentProgram)
        allErrors.addAll(topResult.errors)
        if (topResult.errors.any { !it.startsWith("warning:") }) return SemanticStage(allErrors, currentProgram)
        currentProgram = topResult.program
        if (stage == "semantic-top") return SemanticStage(allErrors, currentProgram)

        val collectErrors = SymbolCollector().collect(currentProgram, table)
        allErrors.addAll(collectErrors)
        if (stage == "semantic-collect") return CollectStage(allErrors, TableDump.of(table))
        if (collectErrors.isNotEmpty()) return SemanticStage(allErrors, currentProgram)

        val topLevelConstants = topLevelCtfe.topLevelConstants
        val accessErrors = SignatureAccessChecker.check(currentProgram)
        allErrors.addAll(accessErrors)
        if (accessErrors.isNotEmpty()) return SemanticStage(allErrors, currentProgram)
        var iteration = 0
        while (iteration < 100) {
            iteration++
            val ctfeResult = CtfeEvaluator(table)
                .apply { seedConstants = topLevelConstants; seedConstantTypes = topLevelCtfe.topLevelConstantTypes }
                .evaluate(currentProgram)
            allErrors.addAll(ctfeResult.errors)
            if (ctfeResult.errors.any { !it.startsWith("warning:") }) return SemanticStage(allErrors, currentProgram)
            currentProgram = ctfeResult.program
            if (!ctfeResult.changed) break
        }
        if (stage == "semantic-ctfe") return SemanticStage(allErrors, currentProgram)

        val typeResolver = TypeResolver(table)
        val typeErrors = typeResolver.resolve(currentProgram)
        if (typeResolver.tupleDemands.isNotEmpty()) {
            return TypesStage(allErrors + typeErrors, currentProgram, typeResolver.tupleDemands.toList(), emptyList(), emptyList())
        }
        val boundErrors = BoundChecker.check(currentProgram, table)
        if (typeErrors.isNotEmpty() || boundErrors.isNotEmpty()) {
            allErrors.addAll(typeErrors)
            allErrors.addAll(boundErrors.filter { it !in typeErrors })
            return TypesStage(
                allErrors, currentProgram, emptyList(),
                typeResolver.unresolvedSymbols, typeResolver.redundantVariantQualifiers,
            )
        }
        if (iteration >= 100) {
            allErrors.add("CTCE stabilization did not converge after 100 iterations")
            return TypesStage(allErrors, currentProgram, emptyList(), emptyList(), emptyList())
        }
        if (stage == "semantic-types") {
            return TypesStage(allErrors, currentProgram, emptyList(), emptyList(), typeResolver.redundantVariantQualifiers)
        }
        error("unknown stage '$stage'")
    }
}

/** What `compile` dumps at stage 6: the IR as lowered, then as the release build optimizes it. */
private data class IrStage(val ir: IrProgram, val optimizedIr: IrProgram)

/** Thrown by the IR probe to stop a compilation before the backends, carrying what it saw. */
private class IrProbeStop(val ir: IrProgram, val optimizedIr: IrProgram) : RuntimeException(null, null, false, false)

/** Thrown by the probe to stop a compilation at the semantic boundary, carrying what it saw. */
private class ProbeStop(val program: Program) : RuntimeException(null, null, false, false)

/** What `stage inject` dumps: the library checks a compilation runs, then the injected program. */
private data class InjectStage(
    val unusable: List<String>,
    val imports: List<String>,
    val cycles: List<String>,
    val contracts: List<UnresolvedContractAccess>,
    val typeAccess: TypeAccessValidation,
    val implPacks: List<String>,
    val privateAccess: List<String>,
    val injected: Program,
)

/** The parser's process-wide fragment-macro tables, saved and restored around an entry. */
private object FragmentMacros {
    private val names = listOf("fragmentMacros", "fragmentMacroParams", "infixFragmentMacros")

    @Suppress("UNCHECKED_CAST")
    private fun table(name: String): MutableMap<Any?, Any?> {
        val field = Parser::class.java.getDeclaredField(name)
        field.isAccessible = true
        return field.get(null) as MutableMap<Any?, Any?>
    }

    fun snapshot(): List<Map<Any?, Any?>> = names.map { LinkedHashMap(table(it)) }

    fun restore(saved: List<Map<Any?, Any?>>) {
        names.zip(saved).forEach { (name, map) -> table(name).apply { clear(); putAll(map) } }
    }
}

/**
 * The canonical dump (CPP_PORT_PLAN.md §8): every constructor property of every
 * data class, in declaration order, found by reflection so that no field can be
 * skipped by accident.
 */
object Dump {
    fun of(value: Any?): String = StringBuilder().also { write(value, it, 0) }.toString()

    private fun indent(sb: StringBuilder, n: Int) {
        repeat(n) { sb.append(' ') }
    }

    fun write(value: Any?, sb: StringBuilder, ind: Int) {
        when (value) {
            null -> sb.append("nil")
            is String -> sb.append(quote(value))
            is Boolean -> sb.append(value.toString())
            is Int, is Long, is Short, is Byte -> sb.append(value.toString())
            is Double -> sb.append(value.toString()).append('#').append(java.lang.Long.toHexString(value.toRawBits()))
            is Float -> sb.append(value.toString()).append("f#").append(Integer.toHexString(value.toRawBits()))
            is Char -> sb.append("'").append(value.code).append("'")
            is Enum<*> -> sb.append(value.name)
            is Set<*> -> collection("#{", "}", value, sb, ind)
            is Collection<*> -> collection("[", "]", value, sb, ind)
            is Map<*, *> -> {
                if (value.isEmpty()) {
                    sb.append("{}")
                } else {
                    sb.append('{')
                    for ((k, v) in value) {
                        sb.append('\n')
                        indent(sb, ind + 2)
                        write(k, sb, ind + 2)
                        sb.append(' ')
                        write(v, sb, ind + 2)
                    }
                    sb.append('\n')
                    indent(sb, ind)
                    sb.append('}')
                }
            }
            else -> node(value, sb, ind)
        }
    }

    private fun collection(open: String, close: String, items: Collection<*>, sb: StringBuilder, ind: Int) {
        if (items.isEmpty()) {
            sb.append(open).append(close)
            return
        }
        sb.append(open)
        for (item in items) {
            sb.append('\n')
            indent(sb, ind + 2)
            write(item, sb, ind + 2)
        }
        sb.append('\n')
        indent(sb, ind)
        sb.append(close)
    }

    private fun node(value: Any, sb: StringBuilder, ind: Int) {
        val cls = value.javaClass
        val name = displayName(cls)
        val components = generateSequence(1) { it + 1 }
            .map { n -> cls.methods.firstOrNull { it.name == "component$n" && it.parameterCount == 0 } }
            .takeWhile { it != null }
            .map { it!! }
            .toList()
        if (components.isEmpty()) {
            val isObject = cls.declaredFields.any { it.name == "INSTANCE" && Modifier.isStatic(it.modifiers) }
            check(isObject) { "the oracle cannot dump ${cls.name}: it is neither a data class nor an object" }
            sb.append(name)
            return
        }
        val fields = cls.declaredFields.filter { !Modifier.isStatic(it.modifiers) && !it.isSynthetic }
        check(fields.size >= components.size) { "${cls.name}: fewer fields than components" }
        sb.append('(').append(name)
        components.forEachIndexed { i, component ->
            sb.append('\n')
            indent(sb, ind + 2)
            sb.append(fields[i].name).append(' ')
            write(component.invoke(value), sb, ind + 2)
        }
        sb.append('\n')
        indent(sb, ind)
        sb.append(')')
    }

    private fun displayName(cls: Class<*>): String = cls.name.substringAfterLast('.').replace('$', '.')

    fun quote(text: String): String {
        val sb = StringBuilder("\"")
        var i = 0
        while (i < text.length) {
            val c = text[i]
            when {
                c == '"' -> sb.append("\\\"")
                c == '\\' -> sb.append("\\\\")
                c == '\n' -> sb.append("\\n")
                c == '\r' -> sb.append("\\r")
                c == '\t' -> sb.append("\\t")
                c.code < 0x20 || c.code == 0x7F -> sb.append("\\u").append(hex4(c.code))
                c.isHighSurrogate() && i + 1 < text.length && text[i + 1].isLowSurrogate() -> {
                    sb.append(c).append(text[i + 1])
                    i++
                }
                c.isSurrogate() -> sb.append("\\u").append(hex4(c.code))
                else -> sb.append(c)
            }
            i++
        }
        return sb.append('"').toString()
    }

    private fun hex4(code: Int): String = code.toString(16).uppercase().padStart(4, '0')
}
