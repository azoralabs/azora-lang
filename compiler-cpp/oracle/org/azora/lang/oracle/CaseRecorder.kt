/* Copyright 2026 AzoraLabs. Licensed under the Apache License, Version 2.0. */
package org.azora.lang.oracle

import java.io.File
import java.lang.ref.WeakReference
import kotlin.test.Test
import org.azora.lang.CaseProbe
import org.azora.lang.CompilationResult
import org.azora.lang.CompileEvent
import org.azora.lang.Compiler
import org.azora.lang.LibrarySource
import org.azora.lang.Sha256
import org.azora.lang.backend.LlvmCodegen
import org.azora.lang.backend.WasmAssembler
import org.azora.lang.backend.WasmAssemblyError
import org.azora.lang.backend.WasmCodegen
import org.azora.lang.backend.WasmHost
import org.azora.lang.diagnostics.AnalysisMode
import org.azora.lang.diagnostics.AnalysisRequest
import org.azora.lang.diagnostics.AzoraDiagnostic
import org.azora.lang.diagnostics.DiagnosticRenderer
import org.azora.lang.diagnostics.RedundantVariantQualifier
import org.azora.lang.diagnostics.SourceKind
import org.azora.lang.diagnostics.SourceSpan
import org.azora.lang.diagnostics.UndefinedSymbol
import org.azora.lang.frontend.AstValidator
import org.azora.lang.frontend.Lexer
import org.azora.lang.frontend.Parser
import org.azora.lang.frontend.Program
import org.azora.lang.frontend.dumpTree
import org.azora.lang.ir.IrGenerator
import org.azora.lang.ir.IrOptimizer
import org.azora.lang.ir.IrProgram
import org.azora.lang.semantic.SemanticPipeline
import org.azora.lang.stdlib.AzStdlib
import org.junit.runner.Description
import org.junit.runner.JUnitCore
import org.junit.runner.notification.RunListener

/**
 * Records the suite's compilations as the C++ compiler's test cases
 * (CPP_PORT_PLAN.md §10). Does nothing unless `AZORA_RECORD_CASES` names a
 * directory; tools/record-cases.sh runs it.
 *
 * It runs every test class of the suite with a [CaseProbe] that notes what each
 * test asks of the compiler, then performs each distinct request once more, from
 * the same starting state, and writes its inputs and outputs. The case format is
 * documented in compiler-cpp/tests/cases/README.md.
 */
class CaseRecorder {
    @Test
    fun record() {
        val directory = System.getenv("AZORA_RECORD_CASES")?.takeIf { it.isNotEmpty() } ?: return
        val notes = SuiteNotes()
        val result = JUnitCore().apply { addListener(notes) }.run(*suite().toTypedArray())
        println("recorder: ${result.runCount} tests, ${result.failureCount} failed, ${notes.cases.size} distinct cases")
        for (failure in result.failures) println("recorder: failed ${failure.description.displayName}: ${failure.message?.lineSequence()?.firstOrNull()}")
        CaseProbe.current = null
        CaseWriter(File(directory)).write(notes)
    }

    /**
     * Every test class beside this one, less the oracle, the tests that replace
     * the standard library, and one that reads a source of another repository.
     */
    private fun suite(): List<Class<*>> {
        val root = testClasses()
        return root.walk().filter { it.extension == "class" }
            .map { it.relativeTo(root).path.removeSuffix(".class").replace(File.separatorChar, '.') }
            .filter { !it.startsWith("org.azora.lang.oracle.") && it !in listOf("org.azora.lang.stdlib.StdlibResolutionTest", "org.azora.lang.codegen.RoboticsEngineTest") }
            .map { Class.forName(it, false, javaClass.classLoader) }
            .filter { type -> type.methods.any { it.isAnnotationPresent(org.junit.Test::class.java) } }
            .sortedBy { it.name }
            .toList()
    }
}

/** The directory the suite's classes were compiled to. */
private fun testClasses(): File = File(CaseRecorder::class.java.protectionDomain.codeSource.location.toURI())

/** One distinct request the suite made: how to write its inputs, and what ran on its result. */
internal class CaseNote(val inputs: CaseInputs) {
    val tests = LinkedHashSet<String>()
    /** The programs interpreted: `ir` or `optimized`, and the arguments given. */
    val runs = LinkedHashSet<Pair<String, List<String>>>()
    /** The backends a test ran on the IR before optimization. */
    val backends = sortedSetOf<String>()
    /** For a parse case: the test went on to semantic analysis. */
    var analyzed = false
}

/** What a case is made from: the request's kind, its options and its sources. */
internal class CaseInputs(val kind: String, val options: List<List<String>>, val files: List<Pair<String, String>>) {
    /** The options file's text, without what ran on the result. */
    fun optionText(): String = (listOf(listOf("kind", kind)) + options).joinToString("") { it.joinToString("\t", postfix = "\n") }

    val key: String = Sha256.hex(optionText() + files.joinToString("") { (name, text) -> "\u0000$name\u0000$text" })
}

/** Runs along with the suite, noting what each test asks of the compiler. */
private class SuiteNotes : RunListener(), CaseProbe {
    val cases = LinkedHashMap<String, CaseNote>()
    val testsWithoutCase = LinkedHashSet<String>()

    /** A source that is a file of std as it stands is no case: std's own files are tested where they are. */
    private val std = AzStdlib.sources.toHashSet()

    private var test: String? = null
    private var noted = false
    private var parsed: CaseNote? = null
    private val stacks = StackWalker.getInstance(StackWalker.Option.RETAIN_CLASS_REFERENCE)
    private val suiteLocation = CaseRecorder::class.java.protectionDomain.codeSource.location

    /** The last compilations' programs, to tell which case an interpreter or backend run belongs to. */
    private val programs = ArrayDeque<Triple<WeakReference<IrProgram>, String, CaseNote>>()

    override fun testStarted(description: Description) {
        test = description.className.removePrefix("org.azora.lang.") + "." + description.methodName
        noted = false
        parsed = null
        CaseProbe.current = this
    }

    override fun testFinished(description: Description) {
        CaseProbe.current = null
        if (!noted) testsWithoutCase += test!!
        test = null
    }

    private fun note(inputs: CaseInputs): CaseNote {
        if (inputs.files.first().second in std) return CaseNote(inputs)
        noted = true
        return cases.getOrPut(inputs.key) { CaseNote(inputs) }.also { note -> test?.let { note.tests += it } }
    }

    /** True when a class of the suite called the probed function itself. */
    private fun calledByTest(): Boolean = stacks.walk { frames ->
        val others = frames.iterator().asSequence().map { it.declaringClass }.dropWhile { it.name.startsWith("org.azora.lang.oracle.") }.iterator()
        val probed = others.next()
        others.asSequence().firstOrNull { it != probed }?.protectionDomain?.codeSource?.location == suiteLocation
    }

    override fun lexed(source: String) {
        if (test == null || !calledByTest()) return
        parsed = note(CaseInputs("parse", emptyList(), listOf("input.az" to source)))
    }

    override fun analyzingProgram(program: Program) {
        if (test == null || !calledByTest()) return
        parsed?.analyzed = true
    }

    override fun compiled(event: CompileEvent) {
        if (test == null) return
        val options = buildList {
            if (!event.release) add(listOf("release", "false"))
            if (event.debug) add(listOf("debug", "true"))
            if (event.warningsAsErrors) add(listOf("warnings-as-errors", "true"))
            if (event.reportExperimental) add(listOf("report-experimental", "true"))
            for ((name, value) in event.defines) add(listOf("define", name, value))
            for (name in event.exports) add(listOf("export", name))
            addAll(libraryOptions(event.libraries))
        }
        val files = listOf("input.az" to event.source) + libraryFiles(event.libraries)
        val note = note(CaseInputs("compile", options, files))
        val result = event.result as? CompilationResult.Success ?: return
        programs.addFirst(Triple(WeakReference(result.optimizedIr), "optimized", note))
        programs.addFirst(Triple(WeakReference(result.ir), "ir", note))
        while (programs.size > 256) programs.removeLast()
    }

    override fun analyzed(libraries: List<LibrarySource>, request: AnalysisRequest) {
        if (test == null) return
        val options = buildList {
            for (source in request.sources) {
                add(listOf("source", source.id.value, source.uri, source.displayPath, source.version?.value?.toString() ?: "-", source.kind.name))
            }
            for (root in request.roots) add(listOf("root", root.value))
            if (request.mode != AnalysisMode.IDE) add(listOf("mode", request.mode.name))
            if (request.policy.warningsAsErrors) add(listOf("warnings-as-errors", "true"))
            if (request.policy.reportExperimental) add(listOf("report-experimental", "true"))
            if (request.policy.maximumDiagnostics != 200) add(listOf("maximum-diagnostics", request.policy.maximumDiagnostics.toString()))
            for ((name, value) in request.defines) add(listOf("define", name, value))
            addAll(libraryOptions(libraries))
        }
        val sources = request.sources.mapIndexed { i, source -> "sources/${i + 1}.az" to source.text }
        note(CaseInputs("analyze", options, sources + libraryFiles(libraries)))
        analysisRequests[CaseInputs("analyze", options, sources + libraryFiles(libraries)).key] = libraries to request
    }

    /** The analyses as asked for: their requests are data already, so writing a case performs the same one. */
    val analysisRequests = HashMap<String, Pair<List<LibrarySource>, AnalysisRequest>>()

    override fun generating(target: String, program: IrProgram) {
        if (test == null || !calledByTest()) return
        val (_, which, note) = programs.firstOrNull { it.first.get() === program } ?: return
        if (which == "ir") note.backends += target
    }

    override fun interpreting(program: IrProgram, arguments: List<String>) {
        if (test == null) return
        val known = programs.firstOrNull { it.first.get() === program }
        if (known != null) {
            known.third.runs += known.second to arguments
        } else if (parsed != null && parsed!!.analyzed) {
            parsed!!.runs += "ir" to arguments
            parsed!!.runs += "optimized" to arguments
        }
    }

    private fun libraryOptions(libraries: List<LibrarySource>): List<List<String>> =
        libraries.map { listOf(if (it.validateModulePath) "library" else "library-unchecked", it.path) }

    private fun libraryFiles(libraries: List<LibrarySource>): List<Pair<String, String>> =
        libraries.mapIndexed { i, library -> "libraries/${i + 1}.az" to library.source }
}

/** Performs each noted request again and writes it, with its outputs, as a case directory. */
private class CaseWriter(private val root: File) {
    private companion object {
        /** Tests of programs whose tasks print as the scheduler runs them; they sort the lines before comparing. */
        val SCHEDULED = setOf("codegen.ThreadLocalTest.threadLocalVarIndependentPerTask")
    }

    private val taken = HashSet<String>()

    fun write(notes: SuiteNotes) {
        for (note in notes.cases.values) {
            val directory = File(root, directoryFor(note.tests.first()))
            val inputs = note.inputs
            check(inputs.options.none { option -> option.any { '\t' in it || '\n' in it } }) { "$directory: an option has a tab or a line break" }
            for ((name, text) in inputs.files) File(directory, name).put(text)
            val extra = buildString {
                if (note.analyzed) append("analyze\ttrue\n")
                for (backend in note.backends) append("ir-backend\t$backend\n")
                for ((program, arguments) in note.runs) append((listOf("run", program) + arguments).joinToString("\t", postfix = "\n"))
                if (note.tests.any { it in SCHEDULED }) append("run-order\tany\n")
            }
            if (inputs.optionText() + extra != "kind\tcompile\n") File(directory, "options.txt").put(inputs.optionText() + extra)
            File(directory, "tests.txt").put(note.tests.joinToString("") { it + "\n" })
            val expected = File(directory, "expected")
            Parser.resetFragmentMacros()
            try {
                when (inputs.kind) {
                    "compile" -> compile(note, expected)
                    "parse" -> parse(note, expected)
                    "analyze" -> analyze(notes.analysisRequests.getValue(inputs.key), expected)
                }
            } catch (e: Exception) {
                println("recorder: $directory failed: ${failure(e).trimEnd()}")
                expected.deleteRecursively()
                File(expected, "result.txt").put(failure(e))
            }
        }
        File(root, "tests-without-cases.txt").put(notes.testsWithoutCase.joinToString("") { it + "\n" })
        println("recorder: ${notes.testsWithoutCase.size} tests made no case")
    }

    private fun File.put(text: String) {
        parentFile.mkdirs()
        writeText(text)
    }

    /**
     * The digest of [program]'s whole dump. An inferred member's site is a
     * number unique in the process, so the dump's sites are counted from one.
     */
    private fun treeDigest(program: Program): String {
        val sites = HashMap<String, Int>()
        val text = Dump.of(program).lineSequence().joinToString("\n") { line ->
            val name = line.trimStart()
            if (name.startsWith("site ") && name.drop(5).all { it.isDigit() }) {
                line.substring(0, line.length - name.length) + "site " + sites.getOrPut(name) { sites.size + 1 }
            } else {
                line
            }
        }
        return Sha256.hex(text)
    }

    /** `codegen/RangeTest/counts`, with `-2`, `-3` ... for the test's further requests. */
    private fun directoryFor(test: String): String {
        val parts = test.split('.', limit = 3)
        val name = if (parts.size == 3) parts else listOf("compiler") + parts
        val path = name.joinToString("/") { part -> part.map { if (it.isLetterOrDigit() && it.code < 128 || it in "_-") it else '-' }.joinToString("") }
        var unique = path
        var n = 2
        while (!taken.add(unique.lowercase())) unique = "$path-${n++}"
        return unique
    }

    private fun compile(note: CaseNote, expected: File) {
        val options = note.inputs.options
        fun flag(name: String): Boolean? = options.firstOrNull { it[0] == name }?.let { it[1].toBoolean() }
        val libraries = libraries(note)
        val compiler = Compiler(libraries, exports = options.filter { it[0] == "export" }.map { it[1] }.toCollection(LinkedHashSet()))
        val result = compiler.compile(
            note.inputs.files.first().second,
            warningsAsErrors = flag("warnings-as-errors") ?: false,
            release = flag("release") ?: true,
            debug = flag("debug") ?: false,
            defines = options.filter { it[0] == "define" }.associate { it[1] to it[2] },
            reportExperimental = flag("report-experimental") ?: false,
        )
        when (result) {
            is CompilationResult.Failure -> File(expected, "result.txt").put(
                "failure\n" + section("errors", result.errors) + diagnosticSection(result.diagnostics),
            )
            is CompilationResult.Success -> {
                val release = flag("release") ?: true
                File(expected, "ir.txt").put(result.ir.prettyPrint() + "\n")
                if (release) File(expected, "optimized-ir.txt").put(result.optimizedIr.prettyPrint() + "\n")
                val derived = StringBuilder("digest ast ${treeDigest(result.ast)}\n")
                if ("llvm" !in result.backendErrors) File(expected, "llvm.ll").put(result.llvm)
                if ("wasm" !in result.backendErrors) {
                    File(expected, "wasm.wat").put(result.wasm)
                    derived.append(wasmDigests(result.wasm))
                }
                File(expected, "result.txt").put(
                    "success\n" + section("warnings", result.warnings) + diagnosticSection(result.diagnostics) +
                        result.backendErrors.entries.joinToString("") { (target, why) -> section("$target error", listOf(why)) } + derived,
                )
                afterwards(note, expected, result.ir, result.optimizedIr)
            }
        }
    }

    /** What the tests ran on the case's programs: backends on the IR as lowered, and the interpreter. */
    private fun afterwards(note: CaseNote, expected: File, ir: IrProgram, optimized: IrProgram) {
        if (ir !== optimized) for (target in note.backends) {
            val text = try {
                if (target == "llvm") LlvmCodegen().generate(ir) else WasmCodegen().generate(ir)
            } catch (e: IllegalStateException) {
                "error: ${e.message}\n"
            }
            File(expected, if (target == "llvm") "ir-llvm.ll" else "ir-wasm.wat").put(text)
        }
        if (note.runs.isEmpty()) return
        File(expected, "run.txt").put(
            note.runs.joinToString("") { (program, arguments) ->
                "====== " + (listOf(program) + arguments).joinToString(" ") + "\n" +
                    InterpretRun.render(if (program == "ir") ir else optimized, arguments) + "\n"
            },
        )
    }

    private fun libraries(note: CaseNote): List<LibrarySource> {
        val texts = note.inputs.files.filter { it.first.startsWith("libraries/") }.map { it.second }
        return note.inputs.options.filter { it[0] == "library" || it[0] == "library-unchecked" }
            .mapIndexed { i, option -> LibrarySource(option[1], texts[i], validateModulePath = option[0] == "library") }
    }

    private fun wasmDigests(wat: String): String {
        val binary = try {
            Sha256.hex(WasmAssembler.assemble(wat).joinToString("") { "%02x".format(it) })
        } catch (e: WasmAssemblyError) {
            "the WebAssembly text did not assemble: ${e.message}"
        }
        return "digest wasm-host ${Sha256.hex(WasmHost.glueFor(wat))}\ndigest wasm-binary $binary\n"
    }

    /** The source alone: its tree, what the validator says of it and, when the test asked, its analysis and IR. */
    private fun parse(note: CaseNote, expected: File) {
        val source = note.inputs.files.first().second
        val program = try {
            Parser(Lexer(source).tokenize()).parse()
        } catch (e: Exception) {
            File(expected, "ast.txt").put(failure(e))
            return
        }
        File(expected, "ast.txt").put(program.dumpTree() + "\n")
        val result = StringBuilder("digest ast ${treeDigest(program)}\n" + section("validator", guarded { AstValidator(emptyMap()).validate(program) }))
        if (note.analyzed) {
            val semantic = SemanticPipeline().analyze(program)
            result.append("digest analyzed ${treeDigest(semantic.program)}\n" + section("semantic", semantic.errors))
            File(expected, "analyzed.txt").put(semantic.program.dumpTree() + "\n")
            if (semantic.errors.none { !it.startsWith("warning:") }) {
                try {
                    val ir = IrGenerator(semantic.symbolTable).generate(semantic.program)
                    val optimized = IrOptimizer().optimize(ir)
                    File(expected, "ir.txt").put(ir.prettyPrint() + "\n")
                    File(expected, "optimized-ir.txt").put(optimized.prettyPrint() + "\n")
                    File(expected, "ir-llvm.ll").put(
                        try { LlvmCodegen().generate(ir) } catch (e: IllegalStateException) { "error: ${e.message}\n" },
                    )
                    afterwards(note, expected, ir, optimized)
                } catch (e: Exception) {
                    result.append(section("ir", listOf(failure(e).trimEnd())))
                }
            }
        }
        File(expected, "result.txt").put(result.toString())
    }

    private fun analyze(request: Pair<List<LibrarySource>, AnalysisRequest>, expected: File) {
        val snapshot = Compiler(request.first).analyze(request.second)
        val text = AnalysisText(snapshot)
        File(expected, "result.txt").put(diagnosticSection(snapshot.diagnostics) + "program ${snapshot.program != null}\n")
        File(expected, "analysis.txt").put(
            text.protocol() + request.second.sources.joinToString("") { "=== ${it.id.value}\n" + text.queries(it) } + "=== facts\n" + text.facts(),
        )
    }

    private fun guarded(block: () -> List<String>): List<String> = try { block() } catch (e: Exception) { listOf(failure(e).trimEnd()) }

    private fun failure(e: Exception): String = "(Failure ${e.javaClass.simpleName} ${Dump.quote(e.message ?: "null")})\n"

    /** `name:` and each item on a line of its own, its further lines indented; nothing when there are none. */
    private fun section(name: String, items: List<String>): String =
        if (items.isEmpty()) "" else "$name:\n" + items.joinToString("") { "- " + it.replace("\n", "\n  ") + "\n" }

    private fun diagnosticSection(diagnostics: List<AzoraDiagnostic>): String = section("diagnostics", diagnostics.map(::diagnosticText))

    private fun at(span: SourceSpan): String = "${span.source.value}:${span.start.value}-${span.endExclusive.value}"

    /** Everything a diagnostic carries, a line for each part it has. */
    private fun diagnosticText(d: AzoraDiagnostic): String = buildString {
        append("${d.code.value} ${d.severity} ${d.stage} ${at(d.primary.span)}")
        d.primary.label?.let { append(' ').append(Dump.quote(it)) }
        append("\n").append(DiagnosticRenderer.summary(d))
        when (d) {
            is UndefinedSymbol -> {
                append("\nsymbol ${d.symbol} ${d.namespace} provider ${d.providerModule ?: "-"}")
                for (candidate in d.candidates) append("\ncandidate ${candidate.name} ${candidate.declaration?.let(::at) ?: "-"}")
            }
            is RedundantVariantQualifier -> append("\nqualifier ${d.qualifier} variant ${d.variant}")
            else -> {}
        }
        for (related in d.related) append("\nrelated ${at(related.span)} ${related.message}")
        for (note in d.notes) append("\nnote ${note.message}")
        for (suggestion in d.suggestions) append("\nsuggestion ${suggestion.message}")
        for (fix in d.fixes) {
            append("\nfix ${fix.id.value} ${fix.kind} ${fix.applicability}${if (fix.preferred) " preferred" else ""} ${fix.resolver?.value ?: "-"} ${fix.title}")
            for (edit in fix.edits) {
                append("\nedit ${edit.source.value} ${at(edit.range)} ${Dump.quote(edit.replacement)}")
                append(" expects ${edit.expectedText?.let(Dump::quote) ?: "-"} version ${edit.requiredVersion?.value ?: "-"}")
            }
        }
        if (d.tags.isNotEmpty()) append("\ntags ${d.tags.joinToString(" ")}")
        d.suppression?.let { append("\nsuppression ${it.value}") }
    }
}
