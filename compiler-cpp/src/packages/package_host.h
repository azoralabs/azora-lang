// What the package manager needs from the machine: files, a process, the
// environment; and the path arithmetic it uses on them. Paths are absolute and
// `/`-separated.
#pragma once

#include "base/process.h"

#include <optional>
#include <string>
#include <vector>

namespace azora {

namespace PackageHost {
/** The text of [path]. Fails (IllegalState) when it cannot be read. */
std::string readText(const std::string& path);

/** The `.az` files under [dir], recursively, sorted by path. Hidden directories hold staged copies and caches, never sources. */
std::vector<std::string> azoraSources(const std::string& dir);

/** [path] with `.` and `..` resolved and symbolic links followed; what does not exist keeps its name. */
std::string canonical(const std::string& path);

/**
 * Runs [command] in [directory] and waits; stdout and stderr together. A
 * program that cannot be started answers exit status 127 and the reason.
 */
ProcessOutput run(const std::vector<std::string>& command, const std::optional<std::string>& directory = std::nullopt);

/** The user's home directory. */
std::string home();
}  // namespace PackageHost

/** `/`-separated path arithmetic. A Windows drive (`c:/`) or share (`//host/share`) is a root of its own. */
namespace Paths {
std::string join(const std::string& base, const std::string& relative);
std::string parent(const std::string& path);
/** [path] relative to [base], both canonical. Other drives or shares keep their absolute path. */
std::string relative(const std::string& base, const std::string& path);
}  // namespace Paths

}  // namespace azora
