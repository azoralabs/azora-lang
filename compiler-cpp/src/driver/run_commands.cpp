// See run_commands.h.
#include "driver/run_commands.h"

#include "backend/interp_value.h"
#include "backend/ir_interpreter.h"
#include "base/arena.h"
#include "base/failure.h"
#include "base/fs.h"
#include "base/ordered.h"
#include "base/text.h"
#include "driver/build_config.h"
#include "driver/compiler.h"

#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>

extern char** environ;

namespace azora {

namespace {

void printOut(const std::string& text) {
    std::fwrite(text.data(), 1, text.size(), stdout);
    std::fputc('\n', stdout);
}

void printError(const std::string& text) {
    std::fwrite(text.data(), 1, text.size(), stderr);
    std::fputc('\n', stderr);
}

/** Reports [message] on stderr and exits with [status]. */
[[noreturn]] void exitWith(int status, const std::string& message) {
    std::fflush(stdout);
    printError(message);
    std::exit(status);
}

/** A stack overflow is not a failure the program reports: it ends the process, as an uncaught error does. */
[[noreturn]] void overflowed() {
    std::fflush(stdout);
    printError("Exception in thread \"main\" java.lang.StackOverflowError");
    std::exit(1);
}

/** Text read from a file or a stream: malformed UTF-8 replaced by U+FFFD. */
std::string decoded(std::string_view bytes) { return encodeUtf8(decodeUtf8(bytes)); }

/** The text of [path], or a failure naming it and why it cannot be read. */
std::string readText(const std::string& path) {
    errno = 0;
    std::optional<std::string> bytes = readFile(path);
    if (!bytes) {
        int reason = errno;
        fail(path + " (" + (reason != 0 ? std::strerror(reason) : "cannot be read") + ")");
    }
    return decoded(*bytes);
}

// -- Paths, as a file's path names them ------------------------------------------------------

/** [path] with repeated separators collapsed and a trailing one dropped. */
std::string normalized(const std::string& path) {
    std::string out;
    for (char c : path) {
        if (c == '/' && !out.empty() && out.back() == '/') continue;
        out += c;
    }
    if (out.size() > 1 && out.back() == '/') out.pop_back();
    return out;
}

/** [path] resolved against the working directory when it is relative; `.` and `..` stay. */
std::string absolute(const std::string& path) {
    std::string clean = normalized(path);
    if (startsWith(clean, "/")) return clean;
    std::string base = currentDirectory();
    if (clean.empty()) return base;
    return normalized(base + "/" + clean);
}

std::string nameOf(const std::string& path) {
    size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

/** The directory holding [path], or none for a bare name or the root. */
std::optional<std::string> parentOf(const std::string& path) {
    size_t slash = path.rfind('/');
    if (slash == std::string::npos) return std::nullopt;
    if (slash == 0) return path.size() > 1 ? std::optional<std::string>("/") : std::nullopt;
    return path.substr(0, slash);
}

std::string extensionOf(const std::string& path) {
    std::string name = nameOf(path);
    size_t dot = name.rfind('.');
    return dot == std::string::npos ? "" : name.substr(dot + 1);
}

std::string child(const std::string& directory, const std::string& name) {
    return directory == "/" ? "/" + name : directory + "/" + name;
}

/** [root], then everything below it, each directory before what it holds, in listing order. */
void walkTopDown(const std::string& root, const std::function<void(const std::string&)>& visit) {
    visit(root);
    if (!isDirectory(root)) return;
    for (const std::string& name : listDirectory(root)) walkTopDown(child(root, name), visit);
}

bool sameOrBelow(const std::string& path, const std::string& root) {
    return path == root || startsWith(path, root == "/" ? root : root + "/");
}

// -- Compilation units --------------------------------------------------------------------------

/** The entry module's text, separate from every sibling `.az` file, each an importable library module. */
struct SourceCompilation {
    std::string source;
    std::vector<LibrarySource> libraries;
};

bool isRegexSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\x0B' || c == '\f' || c == '\r'; }
bool isWordChar(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

/** Every position a line starts at: the start, and after each line terminator. */
std::vector<size_t> lineStarts(const std::string& text) {
    std::vector<size_t> starts{0};
    for (size_t i = 0; i < text.size(); i++) {
        unsigned char c = (unsigned char)text[i];
        size_t next = 0;
        if (c == '\n') {
            next = i + 1;
        } else if (c == '\r') {
            if (i + 1 < text.size() && text[i + 1] == '\n') continue;
            next = i + 1;
        } else if (c == 0xC2 && i + 1 < text.size() && (unsigned char)text[i + 1] == 0x85) {
            next = i + 2;
        } else if (c == 0xE2 && i + 2 < text.size() && (unsigned char)text[i + 1] == 0x80 &&
                   ((unsigned char)text[i + 2] == 0xA8 || (unsigned char)text[i + 2] == 0xA9)) {
            next = i + 3;
        } else {
            continue;
        }
        if (next < text.size()) starts.push_back(next);
    }
    return starts;
}

/** The module a source declares: the first `module a.b` header, after any visibility words. */
std::optional<std::string> declaredModule(const std::string& source) {
    static const char* const modifiers[] = {"export", "exposed", "confined", "protected"};
    auto skipSpace = [&](size_t at) {
        while (at < source.size() && isRegexSpace(source[at])) at++;
        return at;
    };
    for (size_t start : lineStarts(source)) {
        size_t at = skipSpace(start);
        while (true) {
            bool advanced = false;
            for (const char* modifier : modifiers) {
                size_t length = std::strlen(modifier);
                if (source.compare(at, length, modifier) == 0 && at + length < source.size() && isRegexSpace(source[at + length])) {
                    at = skipSpace(at + length);
                    advanced = true;
                    break;
                }
            }
            if (!advanced) break;
        }
        if (source.compare(at, 6, "module") != 0) continue;
        at += 6;
        if (at >= source.size() || !isRegexSpace(source[at])) continue;
        at = skipSpace(at);
        if (at >= source.size()) continue;
        char first = source[at];
        if (!((first >= 'A' && first <= 'Z') || (first >= 'a' && first <= 'z') || first == '_')) continue;
        size_t end = at + 1;
        while (end < source.size() && (isWordChar(source[end]) || source[end] == '.')) end++;
        return source.substr(at, end - at);
    }
    return std::nullopt;
}

/**
 * The directory a module's own path is relative to. A file declaring
 * `module engine.ecs` sits at `engine/ecs/…` below its source root, so
 * climbing out of the directories its module path accounts for lands on the
 * root. The file name may or may not repeat the last segment (`engine/ecs.az`
 * and `engine/ecs/ecs.az` both declare `module engine.ecs`), so a segment is
 * credited to the file name only when the enclosing directory has not already
 * claimed it. A file with no module declaration keeps its own directory.
 */
std::optional<std::string> sourceRootOf(const std::string& entryPath, const std::string& source) {
    std::string entry = absolute(entryPath);
    std::optional<std::string> dir = parentOf(entry);
    if (!dir) return std::nullopt;
    std::optional<std::string> declared = declaredModule(source);
    if (!declared) return dir;

    std::vector<std::string> segments = split(*declared, ".");
    std::string current = *dir;
    int64_t index = (int64_t)segments.size() - 1;
    // The IR preview writes an unsaved buffer beside its source as `.azora-preview-<name>.az`;
    // it is still that source for module-root purposes.
    std::string stem = removePrefix(substringBeforeLast(nameOf(entry), "."), ".azora-preview-");
    if (nameOf(current) != segments[(size_t)index] && stem == segments[(size_t)index]) index--;
    while (index >= 0 && nameOf(current) == segments[(size_t)index]) {
        std::optional<std::string> parent = parentOf(current);
        if (!parent) return current;
        current = *parent;
        index--;
    }
    return current;
}

SourceCompilation resolveCompilation(const std::string& entryPath) {
    std::string entrySource = readText(entryPath);
    std::optional<std::string> sourceDir = sourceRootOf(entryPath, entrySource);
    if (!sourceDir) return SourceCompilation{entrySource, {}};

    // A file under the active `std/` package is already one of the standard library's
    // modules: its siblings are not fed back as libraries.
    std::optional<std::string> moduleName = declaredModule(entrySource);
    std::optional<std::string> stdRoot = canonicalPath(child(*sourceDir, "std"));
    std::optional<std::string> entry = canonicalPath(entryPath);
    bool isStdModule = moduleName && (*moduleName == "std" || startsWith(*moduleName, "std."));
    bool isInsideStdRoot = stdRoot && entry && sameOrBelow(*entry, *stdRoot);
    if (isStdModule && isInsideStdRoot) return SourceCompilation{entrySource, {}};

    // Every `.az` file in the source directory and below it, except the entry and any `main.az`.
    std::string entryAbsolute = absolute(entryPath);
    std::vector<std::string> siblings;
    walkTopDown(*sourceDir, [&](const std::string& file) {
        if (isFile(file) && extensionOf(file) == "az" && file != entryAbsolute && nameOf(file) != "main.az") siblings.push_back(file);
    });
    std::stable_sort(siblings.begin(), siblings.end(),
                     [](const std::string& a, const std::string& b) { return compareUtf16(nameOf(a), nameOf(b)) < 0; });

    std::string prefix = *sourceDir == "/" ? "/" : *sourceDir + "/";
    std::vector<LibrarySource> libraries;
    for (const std::string& sibling : siblings) libraries.push_back(LibrarySource{removePrefix(sibling, prefix), readText(sibling), true});
    return SourceCompilation{entrySource, libraries};
}

/**
 * The `config.az` overrides on a command line: `-D NAME=VAL`, `-DNAME=VAL`,
 * `--define=NAME=VAL`, and the named flags for the standard config constants
 * (`--debug`/`--release`, `--test`, `--auto-import-macros`).
 */
OrderedMap<std::string, std::string> parseDefines(const std::vector<std::string>& args) {
    OrderedMap<std::string, std::string> defines;
    auto define = [&](const std::string& assignment) {
        size_t eq = assignment.find('=');
        if (eq == std::string::npos) return;
        defines.set(trim(assignment.substr(0, eq)), trim(assignment.substr(eq + 1)));
    };
    for (const std::string& a : args) {
        if (startsWith(a, "-D") && a.size() > 2 && a[2] == ' ') {
            define(a.substr(3));
        } else if (startsWith(a, "-D") && a.find('=') != std::string::npos) {
            define(a.substr(2));
        } else if (startsWith(a, "--define=")) {
            define(a.substr(9));
        } else if (a == "--debug") {
            defines.set("DEBUG", "true");
            defines.set("RELEASE", "false");
        } else if (a == "--release") {
            defines.set("DEBUG", "false");
            defines.set("RELEASE", "true");
        } else if (a == "--test") {
            defines.set("testMode", "true");
        } else if (a == "--auto-import-macros") {
            defines.set("autoImportMacros", "true");
        }
    }
    return defines;
}

// -- Native test runs ---------------------------------------------------------------------------

/** What a finished process wrote, standard error folded into standard output, and its exit status. */
struct ProcessOutput {
    std::string output;
    int status = 0;
};

/** Runs [command] (its first element a path) and waits for it. */
ProcessOutput capture(const std::vector<std::string>& command) {
    int pipeFds[2];
    if (::pipe(pipeFds) != 0) fail("cannot open a pipe");
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, pipeFds[1], 1);
    posix_spawn_file_actions_adddup2(&actions, pipeFds[1], 2);
    posix_spawn_file_actions_addclose(&actions, pipeFds[0]);
    posix_spawn_file_actions_addclose(&actions, pipeFds[1]);
    std::vector<char*> argv;
    for (const std::string& part : command) argv.push_back(const_cast<char*>(part.c_str()));
    argv.push_back(nullptr);
    pid_t pid = 0;
    int spawned = ::posix_spawn(&pid, command.front().c_str(), &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    ::close(pipeFds[1]);
    if (spawned != 0) {
        ::close(pipeFds[0]);
        fail("Cannot run program \"" + command.front() + "\": error=" + str(spawned) + ", " + std::strerror(spawned));
    }
    std::string bytes;
    char buffer[65536];
    while (true) {
        ssize_t n = ::read(pipeFds[0], buffer, sizeof buffer);
        if (n > 0) {
            bytes.append(buffer, (size_t)n);
        } else if (n == 0 || errno != EINTR) {
            break;
        }
    }
    ::close(pipeFds[0]);
    int status = 0;
    while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    int code = WIFEXITED(status) ? WEXITSTATUS(status) : (WIFSIGNALED(status) ? 128 + WTERMSIG(status) : status);
    return ProcessOutput{decoded(bytes), code};
}

bool isExecutableFile(const std::string& path) { return isFile(path) && ::access(path.c_str(), X_OK) == 0; }

/** The clang to build with: `AZORA_CLANG` when set, else `clang`, as a path or found on PATH. */
std::optional<std::string> findClang() {
    std::optional<std::string> override = envVar("AZORA_CLANG");
    std::string name = override && !isBlank(*override) ? *override : "clang";
    std::vector<std::string> folders;
    for (const std::string& folder : split(envVar("PATH").value_or(""), ":")) {
        size_t from = folder.find_first_not_of('"');
        size_t to = folder.find_last_not_of('"');
        std::string unquoted = from == std::string::npos ? "" : folder.substr(from, to - from + 1);
        if (!unquoted.empty()) folders.push_back(unquoted);
    }
    if (isExecutableFile(name)) return absolute(name);
    if (nameOf(normalized(name)) == name) {
        for (const std::string& folder : folders) {
            std::string candidate = normalized(folder + "/" + name);
            if (isExecutableFile(candidate)) return absolute(candidate);
        }
    }
    return std::nullopt;
}

/** One test's verdict, from whichever backend ran it. */
struct TestOutcome {
    std::string name;
    bool passed = false;
    std::optional<std::string> message;
};

/** The first [count] UTF-16 units of [text]. */
std::string takeUnits(const std::string& text, size_t count) {
    std::u16string units = decodeWtf8(text);
    if (units.size() <= count) return text;
    return encodeUtf8(units.substr(0, count));
}

/** The symbol of every `define void @test_…()` at the start of a line of [llvm], in order. */
std::vector<std::string> testSymbols(const std::string& llvm) {
    std::vector<std::string> symbols;
    const std::string head = "define void @";
    for (size_t start : lineStarts(llvm)) {
        if (llvm.compare(start, head.size(), head) != 0) continue;
        size_t at = start + head.size();
        if (llvm.compare(at, 5, "test_") != 0) continue;
        size_t end = at + 5;
        auto symbolChar = [](char c) { return isWordChar(c) || c == '.' || c == '$'; };
        while (end < llvm.size() && symbolChar(llvm[end])) end++;
        if (end == at + 5) continue;
        // A greedy name gives characters back only to an opening `(`, which no name holds.
        if (llvm.compare(end, 2, "()") != 0) continue;
        symbols.push_back(llvm.substr(at, end - at));
    }
    return symbols;
}

/**
 * Runs a file's `test` blocks as native code, one process per test: a driver
 * `main` is appended that runs the block whose index it is given. A failed
 * assertion aborts its process, ending one test rather than the run. None
 * when the toolchain is unavailable, so no test is reported as passing that
 * never ran.
 */
std::optional<std::vector<TestOutcome>> runTestsViaLlvm(const std::string& llvm, const std::vector<std::string>& testNames,
                                                       const std::vector<std::string>& linkArgs) {
    if (testNames.empty()) return std::vector<TestOutcome>{};
    std::optional<std::string> clang = findClang();
    if (!clang) return std::nullopt;

    // The symbols appear in declaration order, the order the IR lists the tests in.
    std::vector<std::string> symbols = testSymbols(llvm);
    if (symbols.size() != testNames.size()) return std::nullopt;

    // A program's own `main` stays an ordinary function; the driver supplies the entry point.
    std::string body;
    const std::string userMain = "define i32 @main(";
    std::vector<size_t> starts = lineStarts(llvm);
    size_t copied = 0;
    for (size_t start : starts) {
        if (llvm.compare(start, userMain.size(), userMain) != 0) continue;
        body.append(llvm, copied, start - copied);
        body += "define i32 @__az_user_main(";
        copied = start + userMain.size();
    }
    body.append(llvm, copied, std::string::npos);
    bool needsAtoi = body.find("declare i32 @atoi(") == std::string::npos;
    std::string driver = "\n";
    if (needsAtoi) driver += "declare i32 @atoi(i8*)\n";
    driver += "define i32 @main(i32 %argc, i8** %argv) {\n";
    driver += "entry:\n";
    driver += "  %has = icmp sgt i32 %argc, 1\n";
    driver += "  br i1 %has, label %pick, label %done\n";
    driver += "pick:\n";
    driver += "  %slot = getelementptr i8*, i8** %argv, i64 1\n";
    driver += "  %arg = load i8*, i8** %slot\n";
    driver += "  %idx = call i32 @atoi(i8* %arg)\n";
    driver += "  switch i32 %idx, label %done [";
    for (size_t i = 0; i < symbols.size(); i++) driver += " i32 " + str(i) + ", label %case" + str(i);
    driver += " ]\n";
    for (size_t i = 0; i < symbols.size(); i++) {
        driver += "case" + str(i) + ":\n";
        driver += "  call void @" + symbols[i] + "()\n";
        driver += "  br label %done\n";
    }
    driver += "done:\n";
    driver += "  ret i32 0\n";
    driver += "}\n";

    std::optional<std::string> work = createTemporaryDirectory("azora-test");
    if (!work) fail("cannot create a temporary directory");
    struct Cleanup {
        std::string path;
        ~Cleanup() { removeAll(path); }
    } cleanup{*work};
    std::string irFile = *work + "/tests.ll";
    writeFile(irFile, body + driver);
    std::string exe = *work + "/tests";
    std::vector<std::string> build{*clang, irFile, "-o", exe};
    build.insert(build.end(), linkArgs.begin(), linkArgs.end());
#ifdef __linux__
    build.push_back("-lm");
    build.push_back("-pthread");
#endif
    ProcessOutput built = capture(build);
    std::vector<TestOutcome> outcomes;
    if (built.status != 0) {
        for (const std::string& name : testNames) {
            outcomes.push_back(TestOutcome{name, false, "native build failed: " + takeUnits(trim(built.output), 400)});
        }
        return outcomes;
    }
    for (size_t index = 0; index < testNames.size(); index++) {
        ProcessOutput ran = capture({exe, str(index)});
        if (ran.status == 0) {
            outcomes.push_back(TestOutcome{testNames[index], true, std::nullopt});
        } else {
            std::string output = trim(ran.output);
            outcomes.push_back(TestOutcome{testNames[index], false, output.empty() ? "aborted with exit code " + str(ran.status) : output});
        }
    }
    return outcomes;
}

void writeOutput(const std::string& text) {
    std::fwrite(text.data(), 1, text.size(), stdout);
    std::fflush(stdout);
}

}  // namespace

bool namesProject(const std::vector<std::string>& args) {
    if (std::find(args.begin(), args.end(), "--project") != args.end()) return true;
    std::optional<std::string> named;
    for (const std::string& a : args) {
        if (a == "--") break;
        if (!startsWith(a, "-")) {
            named = a;
            break;
        }
    }
    if (named && (endsWith(*named, ".az") || isDirectory(*named))) return false;
    for (const char* manifest : {"package.azon", "workspace.azon", "azora.azon"}) {
        if (isFile(manifest)) return true;
    }
    return false;
}

int runFile(const std::vector<std::string>& args) {
    auto named = std::find_if(args.begin(), args.end(), [](const std::string& a) { return !startsWith(a, "--"); });
    if (named == args.end()) exitWith(ExitStatus::USAGE, "Usage: azora run <file.az>");
    std::string filePath = *named;
    if (!pathExists(filePath)) exitWith(ExitStatus::USAGE, "File not found: " + filePath);

    SourceCompilation unit = resolveCompilation(filePath);
    std::vector<std::string> programArgs(named + 1, args.end());
    Arena arena;
    Compiler compiler(unit.libraries);
    CompileResult result = compiler.compile(arena, unit.source, true, false, parseDefines(args));
    if (!result.success) {
        for (const std::string& error : result.errors) printError(error);
        std::fflush(stdout);
        return ExitStatus::COMPILE_ERROR;
    }
    // Output is written as the program writes it: a long-running program is seen while it
    // runs, and one that fails keeps what it printed first.
    IrInterpreter interpreter;
    interpreter.programArgs = programArgs;
    interpreter.outputSink = writeOutput;
    try {
        interpreter.interpret(*result.ir);
    } catch (const interp::InterpError& failure) {
        if (!failure.isException()) overflowed();
        exitWith(ExitStatus::RUNTIME_FAILURE, failure.messageOrName());
    } catch (const CompileFailure& failure) {
        if (failure.kind == FailureKind::StackOverflow) overflowed();
        exitWith(ExitStatus::RUNTIME_FAILURE, failure.message);
    }
    std::fflush(stdout);
    return 0;
}

int runTests(const std::vector<std::string>& args) {
    if (args.empty()) exitWith(ExitStatus::USAGE, "Usage: azora test <file.az | dir>");
    bool strict = std::find(args.begin(), args.end(), "--strict") != args.end();
    bool native = std::find(args.begin(), args.end(), "--llvm") != args.end();
    std::vector<std::string> linkArgs;
    for (size_t i = 0; i + 1 < args.size(); i++) {
        if (args[i] == "--link") linkArgs.push_back(args[i + 1]);
    }
    std::vector<std::string> positional;
    for (size_t i = 0; i < args.size(); i++) {
        if (!startsWith(args[i], "--") && !(i > 0 && args[i - 1] == "--link")) positional.push_back(args[i]);
    }
    if (positional.empty()) exitWith(ExitStatus::USAGE, "Usage: azora test <file.az | dir> [--llvm] [--link <arg>]");
    std::string target = normalized(positional.front());
    if (!pathExists(target)) exitWith(ExitStatus::USAGE, "Not found: " + target);
    std::vector<std::string> files;
    if (isDirectory(target)) {
        walkTopDown(target, [&](const std::string& file) {
            if (isFile(file) && extensionOf(file) == "az") files.push_back(file);
        });
        std::stable_sort(files.begin(), files.end(), [](const std::string& a, const std::string& b) { return compareUtf16(a, b) < 0; });
    } else {
        files.push_back(target);
    }

    int64_t totalPassed = 0;
    int64_t totalFailed = 0;
    int64_t filesFailed = 0;
    for (const std::string& file : files) {
        Arena arena;
        CompileResult result;
        try {
            SourceCompilation unit = resolveCompilation(file);
            Compiler compiler(unit.libraries);
            result = compiler.compile(arena, unit.source, false, false, parseDefines(args));
        } catch (const CompileFailure& failure) {
            if (failure.kind == FailureKind::StackOverflow) overflowed();
            filesFailed++;
            printOut("✗ " + file + " - parse/compile error");
            printOut("    " + failure.message);
            continue;
        }
        if (!result.success) {
            filesFailed++;
            printOut("✗ " + file + " - compile error");
            for (const std::string& error : result.errors) printOut("    " + error);
            continue;
        }
        std::vector<TestOutcome> results;
        if (native) {
            std::vector<std::string> names;
            for (const IrTopLevelTest* test : result.ir->tests()) names.push_back(test->name);
            std::optional<std::vector<TestOutcome>> ran = runTestsViaLlvm(result.llvm, names, linkArgs);
            if (!ran) {
                filesFailed++;
                printOut("✗ " + file + " - cannot run natively (no clang, or the IR has no test symbols)");
                continue;
            }
            results = std::move(*ran);
        } else {
            std::vector<TestResult> interpreted;
            try {
                interpreted = IrInterpreter().runTests(*result.ir);
            } catch (const interp::InterpError& failure) {
                if (!failure.isException()) overflowed();
                throw;
            } catch (const CompileFailure& failure) {
                if (failure.kind == FailureKind::StackOverflow) overflowed();
                throw;
            }
            for (TestResult& test : interpreted) results.push_back(TestOutcome{test.name, test.passed, test.message});
        }
        if (results.empty()) continue;
        for (const TestOutcome& r : results) {
            if (r.passed) {
                totalPassed++;
            } else {
                totalFailed++;
            }
        }
        for (const TestOutcome& r : results) {
            if (r.passed) {
                printOut("✓ " + file + " :: " + r.name);
            } else {
                printOut("✗ " + file + " :: " + r.name);
                printOut("    " + r.message.value_or("null"));
            }
        }
    }
    std::string summary = str(totalPassed) + " passed, " + str(totalFailed) + " failed";
    if (filesFailed > 0) summary += ", " + str(filesFailed) + " file(s) failed to compile";
    printOut("\n" + summary);
    std::fflush(stdout);
    // A test failure always fails the run; a compile error only under `--strict`, since many
    // test files exercise features not implemented yet.
    return totalFailed > 0 || (strict && filesFailed > 0) ? 1 : 0;
}

int repl() {
    printOut(std::string("Azora ") + BuildConfig::VERSION + " REPL");
    printOut("Type expressions or statements. Type 'exit' to quit.");
    printOut("");

    std::vector<std::string> history;
    while (true) {
        std::fputs("az> ", stdout);
        std::fflush(stdout);
        std::string bytes;
        bool any = false;
        int c;
        while ((c = std::fgetc(stdin)) != EOF) {
            any = true;
            if (c == '\n') break;
            bytes += (char)c;
        }
        if (!any) break;
        if (!bytes.empty() && bytes.back() == '\r') bytes.pop_back();
        std::string line = decoded(bytes);
        std::string trimmed = trim(line);
        if (trimmed == "exit" || trimmed == "quit") break;
        if (isBlank(line)) continue;

        try {
            std::string body;
            for (const std::string& previous : history) body += previous + "\n";
            body += line;
            std::string wrapped = "func main() {\n" + body + "\n}";
            Arena arena;
            Compiler compiler;
            CompileResult result = compiler.compile(arena, wrapped, false);
            if (result.success) {
                std::string output = IrInterpreter().interpret(*result.ir);
                if (!isBlank(output)) printOut(output);
                history.push_back(line);
            } else {
                for (const std::string& error : result.errors) printError(error);
            }
        } catch (const interp::InterpError& failure) {
            if (!failure.isException()) overflowed();
            printError("Error: " + failure.message.value_or("null"));
        } catch (const CompileFailure& failure) {
            if (failure.kind == FailureKind::StackOverflow) overflowed();
            printError("Error: " + failure.message);
        }
        std::fflush(stdout);
    }
    std::fflush(stdout);
    return 0;
}

}  // namespace azora
