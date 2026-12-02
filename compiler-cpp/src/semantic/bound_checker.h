// Every written generic type, and every call
// that writes its type arguments, checked against the bounds its declaration states.
#pragma once

#include "base/arena.h"
#include "frontend/ast.h"
#include "semantic/symbol_table.h"

#include <string>
#include <vector>

namespace azora {
namespace BoundChecker {

/** Every bound violation in [program], as diagnostics. */
std::vector<std::string> check(Arena& arena, const Program& program, const SymbolTable& table);

}  // namespace BoundChecker
}  // namespace azora
