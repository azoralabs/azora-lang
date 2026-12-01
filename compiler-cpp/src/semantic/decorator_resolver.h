// Port of semantic/DecoratorResolver.kt: resolves decorator targets and the
// transitive decorator/spec binding graphs, recording each decorated site's
// conformances.
#pragma once

#include "frontend/ast.h"
#include "semantic/symbol_table.h"

#include <string>
#include <vector>

namespace azora {
namespace DecoratorResolver {

std::vector<std::string> resolve(Arena& arena, const Program& program, SymbolTable& table);

}  // namespace DecoratorResolver
}  // namespace azora
