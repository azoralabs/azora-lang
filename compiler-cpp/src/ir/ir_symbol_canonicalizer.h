// Frontend-qualified symbol identities to
// the canonical Azora IR ABI - one `__` prefix, then namespace and symbol
// segments separated by `_`.
#pragma once

#include "base/arena.h"
#include "base/ordered.h"
#include "ir/ir.h"

#include <string>

namespace azora {
namespace IrSymbolCanonicalizer {

/**
 * [program] with canonical names. [functionNames], when given, receives each
 * function's name before and after.
 */
IrProgram canonicalize(Arena& arena, const IrProgram& program, const OrderedMap<std::string, std::string>& typeNamespaces,
                       OrderedMap<std::string, std::string>* functionNames = nullptr);

}  // namespace IrSymbolCanonicalizer
}  // namespace azora
