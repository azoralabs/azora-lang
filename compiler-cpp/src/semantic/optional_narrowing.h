// Port of semantic/OptionalNarrowing.kt: which optional bindings a condition
// proves non-null, so a read under the test is typed by the inner type.
#pragma once

#include "frontend/ast.h"
#include "semantic/symbol_table.h"

#include <optional>
#include <string>
#include <vector>

namespace azora {
namespace OptionalNarrowing {

/** The names [condition] proves non-null when it evaluates to [outcome]. */
std::vector<std::string> proven(const Expr& condition, bool outcome);
/** The outcome of [logical]'s left operand under which its right operand runs, or none. */
std::optional<bool> rightOperandOutcome(const ExprBinary& logical);
/** Whether running [body] never reaches the statement after it. */
bool exits(const std::vector<Stmt>& body);
/** Whether [symbol] can be narrowed: it cannot be rebound, has plain storage, and holds an optional. */
bool narrowable(const VariableSymbol* symbol);

}  // namespace OptionalNarrowing
}  // namespace azora
