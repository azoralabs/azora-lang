// Port of semantic/TypeFunctionEvaluator.kt: evaluates compile-time
// `deepinline prop` type properties (`promote<T, U>`) wherever a type names one.
#pragma once

#include "base/ordered.h"
#include "frontend/ast.h"

#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace azora {
namespace TypeFunctionEvaluator {

/**
 * Resolves every type-property call reachable from [type]. A substitution value
 * is a list so a variadic generic parameter can expand into several arguments.
 */
TypeRef resolve(Arena& arena, const TypeRef& type, const std::vector<TypeFunctionDecl>& declarations,
                const OrderedMap<std::string, std::vector<TypeRef>>& substitutions = {},
                const std::unordered_set<std::string>& unresolvedParams = {});

/** The declaration name [type] refers to, if it names a `deepinline prop`. */
std::optional<std::string> declarationNameFor(const TypeRefNamed& type, const std::vector<std::string>& declaredNames);

}  // namespace TypeFunctionEvaluator
}  // namespace azora
