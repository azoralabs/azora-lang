// The operating-system and filesystem services `std.os` and `std.filesystem`
// are built on, as the interpreter provides them.
//
// Every filesystem operation reports failure as the name of the `FileError`
// variant that describes it ("NotFound", "PermissionDenied", "AlreadyExists",
// "NotADirectory", "IsADirectory", "DirectoryNotEmpty", "ReadFailed",
// "WriteFailed", "InvalidPath", "Unsupported"), so the mapping from the
// platform's errors to the language's happens once, here.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace azora {

/** Success with a value, or the name of the `FileError` variant that describes the failure. */
template <class T>
struct FsOutcome {
    std::optional<T> value;
    std::optional<std::string> error;

    static FsOutcome of(T value) { return FsOutcome{std::move(value), std::nullopt}; }
    static FsOutcome failed(std::string error) { return FsOutcome{std::nullopt, std::move(error)}; }
};

/** What fsStat found: kind name, size in bytes, and modification time. */
struct FsInfo {
    std::string kind;
    int64_t size = 0;
    int64_t modifiedSeconds = 0;
    int64_t modifiedNanoseconds = 0;
};

/** The bytes of [path]. */
FsOutcome<std::string> fsReadBytes(const std::string& path);
/** The text of [path], malformed UTF-8 replaced by U+FFFD. */
FsOutcome<std::string> fsReadText(const std::string& path);
/** Writes [content]; replaces the file in one step unless [append]. Answers the failure, or none. */
std::optional<std::string> fsWriteText(const std::string& path, const std::string& content, bool append);
std::optional<std::string> fsWriteBytes(const std::string& path, const std::string& bytes);
/** Entries under [path], full paths, sorted. */
FsOutcome<std::vector<std::string>> fsList(const std::string& path);
FsOutcome<FsInfo> fsStat(const std::string& path);
/** A predicate, never failing: an unreadable path is not there. */
bool fsExists(const std::string& path);
/**
 * One of the mutating operations, named by [op]: `createDirectory`,
 * `createDirectories`, `remove`, `removeAll`, `copyFile` or `rename`.
 */
std::optional<std::string> fsMutate(const std::string& op, const std::string& from, const std::string& to);
/** The system temporary directory. */
FsOutcome<std::string> fsTemporaryDirectory();
/** A directory that did not exist a moment ago, named after [prefix]. */
FsOutcome<std::string> fsCreateTemporaryDirectory(const std::string& prefix);
/** [path] with symlinks resolved. */
FsOutcome<std::string> fsCanonical(const std::string& path);

/** The value of environment variable [name], or none when it is unset. */
std::optional<std::string> osEnvVar(const std::string& name);
/** Sets [name] to [value]; false when the platform refuses. */
bool osSetEnvVar(const std::string& name, const std::string& value);
/** The process's working directory. */
std::string osCurrentDirectory();
/** Changes the working directory, reporting whether it moved. */
bool osChangeDirectory(const std::string& path);
int32_t osProcessId();

/** What osRunCommand observed. */
struct OsCommandResult {
    std::string output;
    int32_t exitCode = 0;
    bool started = false;
};

/**
 * Runs [command] through the platform shell and waits for it: the exit code
 * and everything it wrote, standard error folded into standard output.
 */
OsCommandResult osRunCommand(const std::string& command);

}  // namespace azora
