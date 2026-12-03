// `azora __parse-job <job>`: the C++ side of the differential checks.
//
// Runs the same commands as the reference side (compiler-cpp/oracle/AstOracle.kt) and writes the
// same canonical dumps, so the two output trees can be compared with cmp.
#include "driver/parse_job.h"

#include "base/dump.h"
#include "base/failure.h"
#include "base/fs.h"
#include "base/text.h"
#include "driver/analysis_protocol.h"
#include "driver/compiler.h"
#include "driver/package_interface.h"
#include "backend/interp_value.h"
#include "backend/ir_interpreter.h"
#include "backend/llvm_codegen.h"
#include "backend/llvm_units.h"
#include "backend/wasm_assembler.h"
#include "backend/wasm_codegen.h"
#include "backend/wasm_host.h"
#include "ir/ir.h"
#include "semantic/semantic_pipeline.h"
#include "frontend/ast.h"
#include "frontend/ast_tree.h"
#include "frontend/ast_validator.h"
#include "frontend/lexer.h"
#include "frontend/macro_expander.h"
#include "frontend/parser.h"
#include "stdlib/std_surface.h"
#include "stdlib/stdlib_injector.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>

#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

namespace azora {

namespace {

const char* failureClassName(FailureKind kind) {
    switch (kind) {
        case FailureKind::IllegalState: return "IllegalStateException";
        case FailureKind::IllegalArgument: return "IllegalArgumentException";
        case FailureKind::NumberFormat: return "NumberFormatException";
        case FailureKind::IndexOutOfBounds: return "IndexOutOfBoundsException";
        case FailureKind::NoSuchElement: return "NoSuchElementException";
        case FailureKind::ClassCast: return "ClassCastException";
        case FailureKind::NullPointer: return "NullPointerException";
        case FailureKind::StackOverflow: return "StackOverflowError";
        case FailureKind::GpuCompile: return "GpuCompileException";
        case FailureKind::UnsupportedOperation: return "UnsupportedOperationException";
    }
    return "Exception";
}

/** Every `.az` file under [dir], depth first, as paths relative to [root]. */
void collectSources(const std::string& root, const std::string& relative, std::vector<std::string>& out) {
    std::string dir = relative.empty() ? root : root + "/" + relative;
    for (const std::string& name : listDirectory(dir)) {
        std::string rel = relative.empty() ? name : relative + "/" + name;
        std::string full = root + "/" + rel;
        if (isDirectory(full)) {
            collectSources(root, rel, out);
        } else if (isFile(full)) {
            size_t dot = name.rfind('.');
            if (dot != std::string::npos && name.substr(dot + 1) == "az") out.push_back(rel);
        }
    }
}

std::string failureText(const CompileFailure& failure) {
    Dumper d;
    d.raw("(Failure ");
    d.raw(failureClassName(failure.kind));
    d.raw(" ");
    d.quoted(failure.message);
    d.raw(")");
    return std::move(d.out);
}

/** How long one interpreted run may take before it is reported as a timeout. */
constexpr int RUN_SECONDS = 20;

void writeAll(int fd, std::string_view text) {
    while (!text.empty()) {
        ssize_t n = ::write(fd, text.data(), text.size());
        if (n < 0) {
            if (errno == EINTR) continue;
            return;
        }
        text.remove_prefix((size_t)n);
    }
}

/** The runtime class a compiler failure raised during a run is reported as. */
const char* failureRuntimeClass(FailureKind kind) {
    switch (kind) {
        case FailureKind::IllegalState: return "java.lang.IllegalStateException";
        case FailureKind::IllegalArgument: return "java.lang.IllegalArgumentException";
        case FailureKind::NumberFormat: return "java.lang.NumberFormatException";
        case FailureKind::IndexOutOfBounds: return "java.lang.IndexOutOfBoundsException";
        case FailureKind::NoSuchElement: return "java.util.NoSuchElementException";
        case FailureKind::ClassCast: return "java.lang.ClassCastException";
        case FailureKind::NullPointer: return "java.lang.NullPointerException";
        case FailureKind::StackOverflow: return "java.lang.StackOverflowError";
        case FailureKind::GpuCompile: return "org.azora.lang.gpu.GpuCompileException";
        case FailureKind::UnsupportedOperation: return "java.lang.UnsupportedOperationException";
    }
    return "java.lang.RuntimeException";
}

/** How a run ended by a failure is reported: its class, then `message ?: toString()`. */
std::string endedBy(const std::string& className, const std::string& message) {
    return "=== failure " + className + "\n" + message + "\n";
}

/** What a bounded run wrote, and how it ended: nothing when its body returned. */
struct BoundedRun {
    std::string written;
    std::string ended;
};

/**
 * Runs [body] in a process of its own, given at most RUN_SECONDS. The body
 * writes its output to the first descriptor it is handed and reports how it
 * ended on the second.
 */
BoundedRun bounded(const std::function<void(int written, int ended)>& body) {
    int out[2];
    int end[2];
    if (::pipe(out) != 0) fail("cannot open a pipe");
    if (::pipe(end) != 0) fail("cannot open a pipe");
    std::fflush(nullptr);
    pid_t child = ::fork();
    if (child < 0) fail("cannot start a process");
    if (child == 0) {
        ::close(out[0]);
        ::close(end[0]);
        body(out[1], end[1]);
        ::_exit(0);
    }
    ::close(out[1]);
    ::close(end[1]);
    BoundedRun run;
    std::string* sinks[2] = {&run.written, &run.ended};
    pollfd fds[2] = {{out[0], POLLIN, 0}, {end[0], POLLIN, 0}};
    int open = 2;
    bool timedOut = false;
    char buffer[65536];
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(RUN_SECONDS);
    while (open > 0) {
        auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        if (left <= 0) {
            timedOut = true;
            break;
        }
        int ready = ::poll(fds, 2, (int)left);
        if (ready < 0) {
            if (errno == EINTR) continue;
            break;
        }
        for (int i = 0; i < 2; i++) {
            if (fds[i].fd < 0 || (fds[i].revents & (POLLIN | POLLHUP | POLLERR)) == 0) continue;
            ssize_t n = ::read(fds[i].fd, buffer, sizeof buffer);
            if (n > 0) {
                sinks[i]->append(buffer, (size_t)n);
            } else if (n == 0 || errno != EINTR) {
                ::close(fds[i].fd);
                fds[i].fd = -1;
                open--;
            }
        }
    }
    if (timedOut) ::kill(child, SIGKILL);
    for (pollfd& fd : fds) {
        if (fd.fd >= 0) ::close(fd.fd);
    }
    int status = 0;
    while (::waitpid(child, &status, 0) < 0 && errno == EINTR) {
    }
    if (timedOut) {
        run.ended = "=== timeout\n";
    } else if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        run.ended = "=== crashed " + str(status) + "\n";
    }
    return run;
}

/** Reports a failure that ended a run on [ended]. */
void reportFailure(int ended, std::exception_ptr failure) {
    try {
        std::rethrow_exception(failure);
    } catch (const interp::InterpError& error) {
        writeAll(ended, endedBy(interp::throwableClassName(error.kind), error.messageOrName()));
    } catch (const CompileFailure& error) {
        writeAll(ended, endedBy(failureRuntimeClass(error.kind), error.message));
    }
}

/**
 * The `interpret` stage's text: what IrInterpreter::interpret wrote, then how
 * the run ended; then, for a program with tests, each IrInterpreter::runTests
 * result.
 */
std::string interpretRun(const IrProgram& ir) {
    BoundedRun ran = bounded([&](int written, int ended) {
        IrInterpreter interpreter;
        interpreter.outputSink = [written](const std::string& text) { writeAll(written, text); };
        try {
            interpreter.interpret(ir);
        } catch (...) {
            reportFailure(ended, std::current_exception());
        }
    });
    std::string out = "=== output\n" + ran.written + "\n" + ran.ended;
    if (!ir.tests().empty()) {
        BoundedRun tested = bounded([&](int written, int ended) {
            IrInterpreter interpreter;
            std::vector<TestResult> results;
            try {
                results = interpreter.runTests(ir);
            } catch (...) {
                reportFailure(ended, std::current_exception());
            }
            std::string text;
            for (const TestResult& result : results) {
                text += result.passed ? "pass " : "fail ";
                text += result.name;
                if (result.message) text += ": " + *result.message;
                text += "\n";
            }
            writeAll(written, text);
        });
        out += "=== tests\n" + tested.written + tested.ended;
    }
    return out;
}

/**
 * The `interface` stage: two PackageBuild builds of one program on an
 * in-memory store, then two of its [edited] text when there is one. Each
 * build's errors, or its notes, link and prepare lists and parts; then every
 * file the store holds, in path order.
 */
std::string interfaceRun(const std::vector<LibrarySource>& libraries, const std::string& source, const std::optional<std::string>& edited) {
    auto less = [](const std::string& a, const std::string& b) { return compareUtf16(a, b) < 0; };
    auto files = std::make_shared<std::map<std::string, std::string, decltype(less)>>(less);
    PackageBuild::Store store;
    store.read = [files](const std::string& path) -> std::optional<std::string> {
        auto found = files->find(path);
        if (found == files->end()) return std::nullopt;
        return found->second;
    };
    store.write = [files](const std::string& path, const std::string& text) { (*files)[path] = text; };
    store.list = [files, less](const std::string& directory) {
        std::string prefix = directory.empty() ? "" : directory + "/";
        std::vector<std::string> names;
        for (const auto& [path, _] : *files) {
            if (!startsWith(path, prefix)) continue;
            std::string name = substringBefore(path.substr(prefix.size()), "/");
            if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
        }
        std::stable_sort(names.begin(), names.end(), less);
        return names;
    };
    store.remove = [files](const std::string& path) {
        for (auto it = files->begin(); it != files->end();) {
            if (it->first == path || startsWith(it->first, path + "/")) it = files->erase(it);
            else ++it;
        }
    };
    PackageBuild build(store, "oracle", [](const LibrarySource&) { return true; });
    std::string out;
    int32_t rounds = edited ? 4 : 2;
    for (int32_t round = 1; round <= rounds; round++) {
        out += "=== build " + str(round) + "\n";
        PackageBuild::Result result = build.compile(round <= 2 ? source : *edited, libraries, 16, {}, true);
        if (!result.outcome) {
            for (const std::string& error : result.errors) out += "error " + error + "\n";
            continue;
        }
        const PackageBuild::Outcome& outcome = *result.outcome;
        for (const std::string& note : outcome.notes) out += "note " + note + "\n";
        for (const std::string& path : outcome.link) out += "link " + path + "\n";
        for (const std::string& path : outcome.prepare) out += "prepare " + path + "\n";
        for (const LlvmUnits::Part& part : outcome.parts) out += "--- part " + part.name + "\n" + part.text + "\n";
    }
    for (const auto& [path, text] : *files) out += "=== file " + path + "\n" + text + "\n";
    return out;
}

struct JobRunner {
    explicit JobRunner(bool writeOutputs) : writeOutputs(writeOutputs) {}

    bool writeOutputs;
    double parseSeconds = 0;

    TypeListEnv stdLists;
    EnumEnv stdEnums;
    TypeListScopes stdListScopes;
    std::string stage = "parse";

    /** What `stage inject` dumps: the library checks a compilation runs, then the injected program. */
    struct InjectStage {
        std::vector<std::string> unusable;
        std::vector<std::string> imports;
        std::vector<std::string> cycles;
        std::vector<UnresolvedContractAccess> contracts;
        TypeAccessValidation typeAccess;
        std::vector<std::string> implPacks;
        std::vector<std::string> privateAccess;
        Program injected;
    };

    /** What a std/libraries/entries command dumps: a program, an error list (validate) or an InjectStage. */
    struct StageResult {
        std::optional<Program> program;
        std::vector<std::string> errors;
        std::optional<InjectStage> inject;
        std::optional<std::string> text;
    };

    /** The injector `stage inject` uses, made on first use as the oracle's lazy one is. */
    std::optional<std::vector<LibrarySource>> injectorSources;
    std::shared_ptr<StdlibInjector> injectorStorage;

    StdlibInjector& injector() {
        if (!injectorStorage) injectorStorage = StdlibInjector::create(injectorSources ? *injectorSources : std::vector<LibrarySource>{});
        return *injectorStorage;
    }

    static void dumpInjectStage(Dumper& d, const InjectStage& v) {
        d.open("InjectStage");
        d.field("unusable", 0), dumpValue(d, v.unusable, 2);
        d.field("imports", 0), dumpValue(d, v.imports, 2);
        d.field("cycles", 0), dumpValue(d, v.cycles, 2);
        d.field("contracts", 0), dumpValue(d, v.contracts, 2);
        d.field("typeAccess", 0), dumpValue(d, v.typeAccess, 2);
        d.field("implPacks", 0), dumpValue(d, v.implPacks, 2);
        d.field("privateAccess", 0), dumpValue(d, v.privateAccess, 2);
        d.field("injected", 0), dumpValue(d, v.injected, 2);
        d.close(0);
    }

    /** The result for [program] at the current [stage]. */
    StageResult staged(Arena& arena, const Program& program) {
        if (stage == "parse") return {program, {}, std::nullopt, std::nullopt};
        if (stage == "macros") return {MacroExpander::expand(arena, program), {}, std::nullopt, std::nullopt};
        if (stage == "tree") return {std::nullopt, {}, std::nullopt, dumpTree(program)};
        if (stage == "validate") {
            OrderedMap<std::string, LibraryDecorator> noLibraries;
            return {std::nullopt, AstValidator(&noLibraries).validate(MacroExpander::expand(arena, program)), std::nullopt, std::nullopt};
        }
        if (stage == "inject") {
            StdlibInjector& libraries = injector();
            InjectStage result;
            result.unusable = libraries.unusableLibraries(program);
            result.imports = libraries.validateImports(program);
            result.cycles = libraries.validateModuleCycles(program);
            result.contracts = libraries.unresolvedContracts(program);
            result.typeAccess = libraries.validateTypeAccess(program);
            result.implPacks = libraries.validateImplPackDeclarations(program);
            result.privateAccess = libraries.validatePrivateAccess(program);
            result.injected = libraries.inject(program);
            return {std::nullopt, {}, std::move(result), std::nullopt};
        }
        fail("unknown stage '" + stage + "'");
    }

    std::vector<std::pair<std::string, std::string>> readList(const std::string& path) {
        std::vector<std::pair<std::string, std::string>> out;
        std::optional<std::string> text = readFile(path);
        if (!text) fail("cannot read list '" + path + "'");
        for (const std::string& line : split(*text, "\n")) {
            if (isBlank(line)) continue;
            std::vector<std::string> parts = split(line, "\t");
            out.emplace_back(parts[0], parts.size() > 1 ? parts[1] : "");
        }
        return out;
    }

    std::string source(const std::string& path) {
        std::optional<std::string> text = readFile(path);
        if (!text) fail("cannot read '" + path + "'");
        return std::move(*text);
    }

    /**
     * Lexes and parses [source] with the given environment, timing only that,
     * and writes the dump (or the oracle's `(Failure ...)` line) to [output].
     */
    void parseOne(const std::string& source, const std::string& output, TypeListEnv* lists, EnumEnv* enums,
                  TypeListScopes* scopes) {
        Arena arena;
        std::optional<StageResult> result;
        std::string failed;
        double start = nowSeconds();
        try {
            Parser parser(arena, Lexer(source).tokenize(), lists, enums, false, scopes);
            result = staged(arena, parser.parse());
        } catch (const CompileFailure& failure) {
            failed = failureText(failure);
        }
        parseSeconds += nowSeconds() - start;
        if (!writeOutputs) return;
        if (result && result->text) {
            writeFile(output, *result->text + "\n");
        } else if (result) {
            Dumper d;
            if (result->program) {
                dumpValue(d, *result->program, 0);
            } else if (result->inject) {
                dumpInjectStage(d, *result->inject);
            } else {
                dumpValue(d, result->errors, 0);
            }
            writeFile(output, d.out + "\n");
        } else {
            writeFile(output, failed + "\n");
        }
    }

    /** AzStdlib.parse: every file in path order, one environment rebuilt from empty. */
    void std(const std::string& root, const std::string& out) {
        std::vector<std::string> files;
        collectSources(root, "", files);
        std::sort(files.begin(), files.end(),
                  [](const std::string& a, const std::string& b) { return compareUtf16(a, b) < 0; });
        stdLists = {};
        stdEnums = {};
        stdListScopes = {};
        if (stage == "surface") {
            std::vector<StdlibFile> sources;
            for (const std::string& relative : files) sources.push_back({relative, source(root + "/" + relative)});
            surface(std::move(sources), out + "/surface.ast");
            return;
        }
        for (const std::string& relative : files) {
            parseOne(source(root + "/" + relative), out + "/" + relative + ".ast", &stdLists, &stdEnums,
                     &stdListScopes);
        }
    }

    /** The stable surface of [sources], and the contradictions in it. */
    void surface(std::vector<StdlibFile> sources, const std::string& output) {
        std::string written;
        double start = nowSeconds();
        try {
            StdSurface::Survey survey = StdSurface::survey(std::move(sources));
            written = survey.listing + "\n=== contradictions\n" + join(survey.contradictions, "\n") + "\n";
        } catch (const CompileFailure& failure) {
            written = failureText(failure) + "\n";
        }
        parseSeconds += nowSeconds() - start;
        if (writeOutputs) writeFile(output, written);
    }

    /** Each file's stable surface, the file alone. */
    void surfaces(const std::string& listPath) {
        for (const auto& [input, output] : readList(listPath)) {
            FragmentMacroTables saved = Parser::fragmentTables();
            surface({{substringAfterLast(input, "/"), source(input)}}, output);
            Parser::fragmentTables() = std::move(saved);
        }
    }

    /** StdlibInjector.create: one shared copy of the std environment for every library. */
    void libraries(const std::string& listPath) {
        if (stage == "surface") return surfaces(listPath);
        TypeListEnv lists = stdLists;
        EnumEnv enums = stdEnums;
        TypeListScopes scopes = stdListScopes;
        for (const auto& [input, output] : readList(listPath)) {
            parseOne(source(input), output, &lists, &enums, &scopes);
        }
    }

    /** Compiler.compile's entry parse: a fresh copy of the std environment per file. */
    void entries(const std::string& listPath) {
        if (stage == "surface") return surfaces(listPath);
        for (const auto& [input, output] : readList(listPath)) {
            std::string text = source(input);
            FragmentMacroTables saved = Parser::fragmentTables();
            TypeListEnv lists = stdLists;
            EnumEnv enums = stdEnums;
            TypeListScopes scopes = stdListScopes;
            parseOne(text, output, &lists, &enums, &scopes);
            Parser::fragmentTables() = std::move(saved);
        }
    }

    /** Compiler(<injector sources>).compile(source) up to the first semantic analysis. */
    void compile(const std::string& listPath) {
        Compiler compiler(injectorSources ? *injectorSources : std::vector<LibrarySource>{});
        for (const auto& [input, output] : readList(listPath)) {
            std::string text = source(input);
            Arena arena;
            std::optional<FrontendResult> result;
            if (stage == "interface") {
                // PackageBuild (release, 16 parts, every library a package) on a fresh in-memory
                // store: the first build makes the interface, the second is built on it; then
                // the same for `<entry>.edited` when it exists.
                std::string written;
                double start = nowSeconds();
                try {
                    written = interfaceRun(injectorSources ? *injectorSources : std::vector<LibrarySource>{}, text, readFile(input + ".edited")) +
                              "\n";
                } catch (const CompileFailure& failure) {
                    written = failureText(failure) + "\n";
                }
                parseSeconds += nowSeconds() - start;
                if (writeOutputs) writeFile(output, written);
                continue;
            }
            if (stage == "compile") {
                // The whole compile (release): its errors, or its warnings, the LLVM target's
                // error and the module text.
                std::string written;
                double start = nowSeconds();
                try {
                    IrResult lowered = compiler.lower(arena, text);
                    if (!lowered.optimizedIr) {
                        Dumper d;
                        dumpValue(d, lowered.errors, 0);
                        written = d.out + "\n";
                    } else {
                        std::optional<std::string> llvmError;
                        std::string llvm;
                        try {
                            LlvmCodegen codegen;
                            llvm = codegen.generate(*lowered.optimizedIr);
                        } catch (const CompileFailure& failure) {
                            if (failure.kind != FailureKind::IllegalState) throw;
                            llvmError = failure.message;
                        }
                        Dumper d;
                        d.open("CompileStage");
                        d.field("warnings", 0), dumpValue(d, lowered.warnings, 2);
                        d.field("llvmError", 0), dumpValue(d, llvmError, 2);
                        d.close(0);
                        written = d.out + "\n" + llvm + "\n";
                    }
                } catch (const CompileFailure& failure) {
                    written = failureText(failure) + "\n";
                }
                parseSeconds += nowSeconds() - start;
                if (writeOutputs) writeFile(output, written);
                continue;
            }
            if (stage == "analyze") {
                // Compiler.analyze on the file alone: the protocol line, then each identifier's
                // hover, definition and completions where any is known.
                std::string written;
                double start = nowSeconds();
                try {
                    SourceUnit unit{input, input, input, text, std::nullopt, SourceKind::USER};
                    AnalysisRequest request;
                    request.sources = {unit};
                    request.roots = {unit.id};
                    AnalysisSnapshot snapshot = compiler.analyze(arena, request);
                    AnalysisProtocol protocol(snapshot);
                    written = protocol.line(0, "") + "\n";
                    std::vector<Token> tokens;
                    try {
                        tokens = Lexer(text).tokenize();
                    } catch (const CompileFailure&) {
                    }
                    StringLineIndex lines(text);
                    for (const Token& token : tokens) {
                        if (token.type != TokenType::IDENTIFIER || token.line < 1 || token.column < 1) continue;
                        std::optional<int32_t> offset = lines.offset(SourcePosition{token.line - 1, token.column - 1});
                        if (!offset) continue;
                        std::string hover = protocol.hover(unit.id, *offset);
                        std::string definition = protocol.definition(unit.id, *offset);
                        std::string complete = protocol.complete(unit.id, *offset, "");
                        if (hover == "null" && definition == "null" && complete == "[]") continue;
                        written += str(token.line) + ":" + str(token.column) + " {\"hover\":" + hover + ",\"definition\":" + definition +
                                   ",\"complete\":" + complete + "}\n";
                    }
                    // Every fact, in the order recorded: the queries above read only some of them.
                    auto json = [](const std::string& value) { return AnalysisProtocol::json(value); };
                    for (const auto& [id, symbol] : snapshot.semanticFacts.symbols) {
                        written += "symbol " + json(id) + " " + json(symbol.name) + " " + json(symbol.kind) + " " + json(symbol.type) + " " +
                                   (symbol.declaration ? protocol.range(*symbol.declaration) : "null") + "\n";
                    }
                    for (const SemanticOccurrence& occurrence : snapshot.semanticFacts.occurrences) {
                        std::string visible, members;
                        for (const std::string& id : occurrence.visible) visible += (visible.empty() ? "" : ",") + json(id);
                        for (const std::string& id : occurrence.members) members += (members.empty() ? "" : ",") + json(id);
                        written += "occurrence " + protocol.range(occurrence.span) + " " + (occurrence.type ? json(*occurrence.type) : "null") + " " +
                                   (occurrence.symbol ? json(*occurrence.symbol) : "null") + " [" + visible + "] [" + members + "]\n";
                    }
                } catch (const CompileFailure& failure) {
                    written = failureText(failure) + "\n";
                }
                parseSeconds += nowSeconds() - start;
                if (writeOutputs) writeFile(output, written);
                continue;
            }
            if (stage == "strict") {
                // A compile with warnings as errors: its errors, or `ok`.
                std::string written;
                double start = nowSeconds();
                compiler.warningsAsErrors = true;
                try {
                    IrResult lowered = compiler.lower(arena, text);
                    if (lowered.optimizedIr) {
                        written = "ok\n";
                    } else {
                        Dumper d;
                        dumpValue(d, lowered.errors, 0);
                        written = d.out + "\n";
                    }
                } catch (const CompileFailure& failure) {
                    written = failureText(failure) + "\n";
                }
                parseSeconds += nowSeconds() - start;
                if (writeOutputs) writeFile(output, written);
                continue;
            }
            if (stage == "dumps") {
                // What `azora compile ast` and `ir` print (release and debug), and the optimized
                // IR of the functions and packs the entry itself declares.
                std::string written;
                double start = nowSeconds();
                try {
                    IrResult lowered = compiler.lower(arena, text);
                    if (!lowered.optimizedIr) {
                        Dumper d;
                        dumpValue(d, lowered.errors, 0);
                        written = d.out + "\n";
                    } else {
                        OrderedSet<std::string> own;
                        Parser parser(arena, Lexer(text).tokenize());
                        for (const TopLevel& item : parser.parse().items) {
                            if (const auto* func = as<TopLevelFunc>(item)) own.add(func->decl.name);
                            if (const auto* pack = as<TopLevelPack>(item)) own.add(pack->name);
                        }
                        written = dumpTree(*lowered.ast) + "\n=== ir\n" + lowered.ir->prettyPrint() + "\n=== optimized\n" +
                                  lowered.optimizedIr->prettyPrint() + "\n=== own\n" +
                                  (own.empty() ? "" : lowered.optimizedIr->prettyPrint(own)) + "\n";
                    }
                } catch (const CompileFailure& failure) {
                    written = failureText(failure) + "\n";
                }
                parseSeconds += nowSeconds() - start;
                if (writeOutputs) writeFile(output, written);
                continue;
            }
            if (stage == "interpret") {
                // Compiled on through IR generation (release); then the IR `azora run` and
                // `azora test` interpret, run by IrInterpreter.
                std::string written;
                double start = nowSeconds();
                try {
                    IrResult lowered = compiler.lower(arena, text);
                    if (!lowered.optimizedIr) {
                        Dumper d;
                        dumpValue(d, lowered.errors, 0);
                        written = d.out + "\n";
                    } else {
                        written = interpretRun(*lowered.ir) + "\n";
                    }
                } catch (const CompileFailure& failure) {
                    written = failureText(failure) + "\n";
                }
                parseSeconds += nowSeconds() - start;
                if (writeOutputs) writeFile(output, written);
                continue;
            }
            if (stage == "ir" || stage == "llvm" || stage == "llvm-units" || stage == "wasm") {
                std::string failed;
                IrResult lowered;
                double start = nowSeconds();
                try {
                    lowered = compiler.lower(arena, text);
                } catch (const CompileFailure& failure) {
                    failed = failureText(failure);
                }
                parseSeconds += nowSeconds() - start;
                if (!writeOutputs) continue;
                if (!failed.empty()) {
                    writeFile(output, failed + "\n");
                    continue;
                }
                if (stage == "wasm" && lowered.optimizedIr) {
                    start = nowSeconds();
                    std::string written = wasmTarget(*lowered.optimizedIr);
                    parseSeconds += nowSeconds() - start;
                    writeFile(output, written);
                    continue;
                }
                if ((stage == "llvm" || stage == "llvm-units") && lowered.optimizedIr) {
                    // The LLVM text, or the error the backend reports for this program.
                    std::string text;
                    start = nowSeconds();
                    try {
                        LlvmCodegen codegen;
                        text = codegen.generate(*lowered.optimizedIr);
                        if (stage == "llvm-units") {
                            // The parts a 16-part build writes, each under its file name.
                            std::string parts;
                            for (const LlvmUnits::Part& part : LlvmUnits::split(text, 16)) parts += "=== " + part.name + "\n" + part.text;
                            text = std::move(parts);
                        }
                        text += "\n";
                    } catch (const CompileFailure& failure) {
                        Dumper e;
                        if (failure.kind == FailureKind::IllegalState) {
                            e.raw("(LlvmError ");
                            e.quoted(failure.message);
                            e.raw(")");
                            text = e.out + "\n";
                        } else {
                            text = failureText(failure) + "\n";
                        }
                    }
                    parseSeconds += nowSeconds() - start;
                    writeFile(output, text);
                    continue;
                }
                Dumper d;
                if (lowered.ir) {
                    d.open("IrStage");
                    d.field("ir", 0), dumpValue(d, *lowered.ir, 2);
                    d.field("optimizedIr", 0), dumpValue(d, *lowered.optimizedIr, 2);
                    d.close(0);
                } else {
                    dumpValue(d, lowered.errors, 0);
                }
                writeFile(output, d.out + "\n");
                continue;
            }
            std::optional<SemanticResult> semantic;
            std::string failed;
            double start = nowSeconds();
            try {
                result = compiler.frontend(arena, text);
                if (result->program && semanticStop()) {
                    semantic = SemanticPipeline::analyze(arena, *result->program, {}, *semanticStop());
                }
            } catch (const CompileFailure& failure) {
                failed = failureText(failure);
            }
            parseSeconds += nowSeconds() - start;
            if (!writeOutputs) continue;
            if (!failed.empty()) {
                writeFile(output, failed + "\n");
                continue;
            }
            Dumper d;
            if (semantic && stage == "semantic-collect" && semantic->collected) {
                dumpCollectStage(d, *semantic);
            } else if (semantic && stage == "semantic-types" && semantic->typesReached) {
                dumpTypesStage(d, *semantic);
            } else if (semantic && stage == "semantic-all") {
                dumpAnalyzed(d, *semantic);
            } else if (semantic) {
                dumpSemanticStage(d, *semantic);
            } else if (result->program) {
                dumpValue(d, *result->program, 0);
            } else {
                dumpValue(d, result->errors, 0);
            }
            writeFile(output, d.out + "\n");
        }
    }

    /**
     * The WebAssembly target's output for [ir]: the text, the JavaScript host
     * beside it, and the binary module in hexadecimal - or the target's error.
     */
    static std::string wasmTarget(const IrProgram& ir) {
        std::string wat;
        try {
            wat = WasmCodegen().generate(ir);
        } catch (const CompileFailure& failure) {
            if (failure.kind != FailureKind::IllegalState) return failureText(failure) + "\n";
            Dumper e;
            e.raw("(WasmError ");
            e.quoted(failure.message);
            e.raw(")");
            return e.out + "\n";
        }
        try {
            return wat + "\n=== host\n" + WasmHost::glueFor(wat) + "\n=== binary\n" + wasmBinary(wat) + "\n";
        } catch (const CompileFailure& failure) {
            return failureText(failure) + "\n";
        }
    }

    /** The binary module [wat] assembles to, in hexadecimal, or why it does not. */
    static std::string wasmBinary(const std::string& wat, bool names = true) {
        static const char digits[] = "0123456789abcdef";
        std::string binary;
        size_t column = 0;
        try {
            for (unsigned char b : WasmAssembler::assemble(wat, names)) {
                if (column == 96) {
                    binary += '\n';
                    column = 0;
                }
                binary += digits[b >> 4];
                binary += digits[b & 0xF];
                column += 2;
            }
        } catch (const WasmAssemblyError& error) {
            return "the WebAssembly text did not assemble: " + error.message;
        }
        return binary;
    }

    /** Assembles each module of each `.wat` file (a `;;;;` line separates two), with and without names. */
    void assemble(const std::string& listPath) {
        for (const auto& [input, output] : readList(listPath)) {
            std::string text = source(input);
            std::string written;
            double start = nowSeconds();
            try {
                for (const std::string& wat : split(text, "\n;;;;\n")) written += wasmBinary(wat) + "\n" + wasmBinary(wat, false) + "\n";
            } catch (const CompileFailure& failure) {
                written = failureText(failure) + "\n";
            }
            parseSeconds += nowSeconds() - start;
            if (writeOutputs) writeFile(output, written);
        }
    }

    /** What `compile` dumps at a stage-5 compare point: the errors so far, then the program. */
    static void dumpSemanticStage(Dumper& d, const SemanticResult& v) {
        d.open("SemanticStage");
        d.field("errors", 0), dumpValue(d, v.errors, 2);
        d.field("program", 0), dumpValue(d, v.program, 2);
        d.close(0);
    }

    static void dumpUnresolved(Dumper& d, const SemanticUnresolvedSymbol& v, int ind) {
        d.open("SemanticUnresolvedSymbol");
        d.field("internalName", ind), dumpValue(d, v.internalName, ind + 2);
        d.field("sourceName", ind), dumpValue(d, v.sourceName, ind + 2);
        d.field("namespace", ind), d.raw(v.namespace_ == SemanticSymbolNamespace::FUNCTION ? "FUNCTION" : "VALUE");
        d.field("line", ind), dumpValue(d, v.line, ind + 2);
        d.field("column", ind), dumpValue(d, v.column, ind + 2);
        d.field("length", ind), dumpValue(d, v.length, ind + 2);
        d.field("renderedMessage", ind), dumpValue(d, v.renderedMessage, ind + 2);
        d.field("scopeAlternatives", ind), dumpValue(d, v.scopeAlternatives, ind + 2);
        d.close(ind);
    }

    static void dumpQualifier(Dumper& d, const SemanticRedundantVariantQualifier& v, int ind) {
        d.open("SemanticRedundantVariantQualifier");
        d.field("qualifier", ind), dumpValue(d, v.qualifier, ind + 2);
        d.field("variant", ind), dumpValue(d, v.variant, ind + 2);
        d.field("line", ind), dumpValue(d, v.line, ind + 2);
        d.field("column", ind), dumpValue(d, v.column, ind + 2);
        d.field("length", ind), dumpValue(d, v.length, ind + 2);
        d.close(ind);
    }

    template <class T, class F>
    static void dumpList(Dumper& d, const std::vector<T>& items, int ind, F&& each) {
        d.raw("[");
        if (!items.empty()) {
            for (const T& item : items) {
                d.out.push_back('\n');
                d.indent(ind + 2);
                each(d, item, ind + 2);
            }
            d.out.push_back('\n');
            d.indent(ind);
        }
        d.raw("]");
    }

    /** What `compile` dumps after type resolution and the bound check (5.5). */
    static void dumpTypesStage(Dumper& d, const SemanticResult& v) {
        d.open("TypesStage");
        d.field("errors", 0), dumpValue(d, v.errors, 2);
        d.field("program", 0), dumpValue(d, v.program, 2);
        d.field("tupleDemands", 0), dumpValue(d, v.tupleDemands, 2);
        d.field("unresolvedSymbols", 0), dumpList(d, v.unresolvedSymbols, 2, dumpUnresolved);
        d.field("redundantVariantQualifiers", 0), dumpList(d, v.redundantVariantQualifiers, 2, dumpQualifier);
        d.close(0);
    }

    static void dumpEffect(Dumper& d, const EffectChecker::EffectInfo& v, int ind) {
        d.open("EffectChecker.EffectInfo");
        d.field("functionName", ind), dumpValue(d, v.functionName, ind + 2);
        d.field("effect", ind), d.raw(EffectChecker::name(v.effect));
        d.close(ind);
    }

    /** What `compile` dumps for the whole SemanticPipeline.analyze (5.6): its SemanticResult but the table. */
    static void dumpAnalyzed(Dumper& d, const SemanticResult& v) {
        d.open("Analyzed");
        d.field("program", 0), dumpValue(d, v.program, 2);
        d.field("effects", 0), dumpList(d, v.effects, 2, dumpEffect);
        d.field("errors", 0), dumpValue(d, v.errors, 2);
        d.field("unresolvedSymbols", 0), dumpList(d, v.unresolvedSymbols, 2, dumpUnresolved);
        d.field("redundantVariantQualifiers", 0), dumpList(d, v.redundantVariantQualifiers, 2, dumpQualifier);
        d.field("tupleDemands", 0), dumpValue(d, v.tupleDemands, 2);
        d.close(0);
    }

    /** What `compile` dumps after symbol collection: the errors so far, then the table. */
    static void dumpCollectStage(Dumper& d, const SemanticResult& v) {
        d.open("CollectStage");
        d.field("errors", 0), dumpValue(d, v.errors, 2);
        d.field("table", 0), dumpTable(d, *v.table, 2);
        d.close(0);
    }

    /** The stage-5 compare point [stage] names, or none for the front half alone. */
    std::optional<SemanticPipeline::Stop> semanticStop() const {
        if (stage == "semantic-top") return SemanticPipeline::Stop::TopLevel;
        if (stage == "semantic-collect") return SemanticPipeline::Stop::Collect;
        if (stage == "semantic-ctfe") return SemanticPipeline::Stop::Ctfe;
        if (stage == "semantic-types") return SemanticPipeline::Stop::Types;
        if (stage == "semantic-all") return SemanticPipeline::Stop::All;
        return std::nullopt;
    }

    void lex(const std::string& listPath) {
        for (const auto& [input, output] : readList(listPath)) {
            std::string text = source(input);
            std::optional<std::vector<Token>> tokens;
            std::string failed;
            double start = nowSeconds();
            try {
                tokens = Lexer(text).tokenize();
            } catch (const CompileFailure& failure) {
                failed = failureText(failure);
            }
            parseSeconds += nowSeconds() - start;
            if (!writeOutputs) continue;
            if (tokens) {
                Dumper d;
                dumpValue(d, *tokens, 0);
                writeFile(output, d.out + "\n");
            } else {
                writeFile(output, failed + "\n");
            }
        }
    }

    void run(const std::vector<std::string>& words) {
        const std::string& command = words[0];
        if (command == "reset") {
            Parser::resetFragmentMacros();
            InferredSites::reset(0);
        } else if (command == "chars") {
            // Only the oracle generates the tables.
        } else if (command == "std") {
            std(words.at(1), words.at(2));
        } else if (command == "libraries") {
            libraries(words.at(1));
        } else if (command == "entries") {
            entries(words.at(1));
        } else if (command == "compile") {
            compile(words.at(1));
        } else if (command == "lex") {
            lex(words.at(1));
        } else if (command == "assemble") {
            assemble(words.at(1));
        } else if (command == "stage") {
            stage = words.at(1);
        } else if (command == "injector") {
            if (injectorSources) fail("one injector per job");
            if (words.at(1) == "std") {
                injectorSources = std::vector<LibrarySource>{};
            } else if (words.at(1) == "libraries") {
                std::vector<LibrarySource> sources;
                // Absolute paths cannot spell a package's module: the path check is off, as for an editor's snapshot.
                for (const auto& [input, output] : readList(words.at(2))) sources.push_back({input, source(input), false});
                injectorSources = std::move(sources);
            } else {
                fail("unknown injector '" + words.at(1) + "'");
            }
        } else {
            fail("unknown job command '" + command + "'");
        }
    }
};

}  // namespace

int runParseJob(const std::string& jobPath) {
    std::optional<std::string> job = readFile(jobPath);
    if (!job) {
        std::fprintf(stderr, "cannot read job '%s'\n", jobPath.c_str());
        return 2;
    }
    std::vector<std::vector<std::string>> commands;
    for (const std::string& raw : split(*job, "\n")) {
        std::string line = trim(raw);
        if (line.empty() || startsWith(line, "#")) continue;
        std::vector<std::string> words;
        for (const std::string& w : split(line, " ")) {
            if (!w.empty()) words.push_back(w);
        }
        commands.push_back(std::move(words));
    }
    int repeat = 1;
    if (const char* env = std::getenv("AZORA_ORACLE_REPEAT")) repeat = std::max(1, std::atoi(env));
    for (int round = 1; round <= repeat; round++) {
        JobRunner runner(round == 1);
        try {
            for (const std::vector<std::string>& words : commands) runner.run(words);
        } catch (const CompileFailure& failure) {
            std::fprintf(stderr, "job failed: %s\n", failure.message.c_str());
            return 1;
        }
        std::printf("c++ round %d: parse %.3f s\n", round, runner.parseSeconds);
    }
    return 0;
}

}  // namespace azora
