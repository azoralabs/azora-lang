// `azora __case`: runs the compiler's test cases (tests/cases, whose README.md
// documents the format) and compares every output with the recorded one.
#pragma once

#include <string>
#include <vector>

namespace azora {

/** `azora __case [--update] [--show] [--together] [--jobs=N] <case or directory of cases>…`. Returns the exit status. */
int runCases(const std::vector<std::string>& args);

}  // namespace azora
