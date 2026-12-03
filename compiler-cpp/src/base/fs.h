// Files and directories through POSIX calls.
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace azora {

/** The bytes of [path], or nullopt when it cannot be read. */
std::optional<std::string> readFile(const std::string& path);

/** Writes [bytes] to [path], creating parent directories. Throws on failure. */
void writeFile(const std::string& path, const std::string& bytes);

/** mkdir -p. */
void makeDirectories(const std::string& path);

bool isDirectory(const std::string& path);
bool isFile(const std::string& path);

/** Names in [path] (no `.`/`..`), unsorted; empty when it is not a directory. */
std::vector<std::string> listDirectory(const std::string& path);

bool pathExists(const std::string& path);

/** Moves [from] to [to], replacing a file there in one step. Throws (IllegalState) on failure. */
void renamePath(const std::string& from, const std::string& to);

/** Removes [path]: a file, or a directory with everything in it. Whatever cannot be removed stays. */
void removeAll(const std::string& path);

/** This process's id. */
int processId();

/** The working directory (getcwd). */
std::string currentDirectory();

/** [path] with repeated separators collapsed and a trailing one dropped. */
std::string normalizedPath(const std::string& path);

/** [path] resolved against the working directory when it is relative; `.` and `..` stay. */
std::string absolutePath(const std::string& path);

/** [path] with symlinks, `.` and `..` resolved (realpath), or nullopt when it does not exist. */
std::optional<std::string> canonicalPath(const std::string& path);

/**
 * Runs [program] (found on PATH) with [arguments], inherited descriptors and
 * environment and no command shell, and waits for it: its exit status, or 128
 * plus the signal that ended it. Fails (IllegalState) when it cannot be started.
 */
int runProcess(const std::string& program, const std::vector<std::string>& arguments);

/** What lstat finds at [path] - "File", "Directory", "Symlink" or "Other" - or nullopt when there is nothing to stat. */
std::optional<std::string> entryKind(const std::string& path);

/**
 * A new, empty directory `<TMPDIR>/<prefix>-XXXXXX` (TMPDIR without trailing `/`,
 * or /tmp), or nullopt when it cannot be made.
 */
std::optional<std::string> createTemporaryDirectory(const std::string& prefix);

/**
 * Writes [bytes] to [path] through a temporary file beside it renamed over it, so
 * a reader sees the old file or the new one. Answers why it failed ("NotFound",
 * "PermissionDenied", "AlreadyExists", "NotADirectory", "IsADirectory",
 * "DirectoryNotEmpty", "ReadFailed" or "WriteFailed"), or nullopt.
 */
std::optional<std::string> replaceFile(const std::string& path, const std::string& bytes);

/** An environment variable, or nullopt when unset. */
std::optional<std::string> envVar(const std::string& name);

/** Monotonic seconds, for timings. */
double nowSeconds();

}  // namespace azora
