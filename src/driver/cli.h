// The `azora` native command line.
#pragma once

#include <string>
#include <vector>

namespace azora {

/** Runs the command [args] (without the program name); its exit status. */
int runCli(const std::vector<std::string>& args);

}  // namespace azora
