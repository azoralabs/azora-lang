// Port of semantic/SymbolCollector.kt: semantic pass 1. Registers every
// declaration - functions, packs, enums, error sets, slots, impl members,
// specs, decorators, conformances - in the SymbolTable without looking inside
// a body, so later passes can refer to anything regardless of order.
#pragma once

#include "frontend/ast.h"
#include "semantic/symbol_table.h"

#include <string>
#include <vector>

namespace azora {
namespace SymbolCollector {

/** Collects [program]'s declarations into [table]; the errors, empty when collection succeeded. */
std::vector<std::string> collect(Arena& arena, const Program& program, SymbolTable& table);

}  // namespace SymbolCollector
}  // namespace azora
