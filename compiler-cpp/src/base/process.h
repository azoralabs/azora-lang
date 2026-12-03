// Child processes through fork and exec.
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace azora {

/** What a finished process wrote, standard error folded into standard output, and its exit status. */
struct ProcessOutput {
    std::string output;
    /** The exit status, or 128 plus the signal that ended it. */
    int status = 0;
    /** The process was still running when its time was up, and was killed. */
    bool timedOut = false;
};

/**
 * Runs [command] (its first element a path, or a name found on PATH) in
 * [directory] and waits for it. Malformed UTF-8 it writes is replaced by U+FFFD.
 * With [seconds], a process still running that long after it closed its output is
 * killed. Fails (IllegalState) when it cannot be started.
 */
ProcessOutput captureProcess(const std::vector<std::string>& command, const std::optional<std::string>& directory = std::nullopt,
                             std::optional<int> seconds = std::nullopt);

/** Runs [command] in [directory] with inherited descriptors and waits for it: its exit status, as captureProcess's. */
int runProcessIn(const std::string& directory, const std::vector<std::string>& command);

}  // namespace azora
