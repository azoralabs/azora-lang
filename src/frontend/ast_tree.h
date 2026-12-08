// A program as an indented tree, for people to read: `azora compile ast`.
#pragma once

#include "frontend/ast.h"

#include <string>

namespace azora {

/** [program] as a tree of its declarations, statements and expressions, one node per line. */
std::string dumpTree(const Program& program);

}  // namespace azora
