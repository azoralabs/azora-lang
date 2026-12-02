// Semantic pass 4, after types are fully
// resolved - locals nothing reads, assignments to undefined names, and borrow
// bindings that do not borrow a stable place.
#pragma once

#include "frontend/ast.h"

#include <string>
#include <vector>

namespace azora {
namespace AllocDropAnalyzer {

/** Every warning and error for the functions of [program]. */
std::vector<std::string> analyze(const Program& program);

}  // namespace AllocDropAnalyzer
}  // namespace azora
