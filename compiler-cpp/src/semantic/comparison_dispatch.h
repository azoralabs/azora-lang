// Port of semantic/ComparisonDispatch.kt: how a comparison or unary operator on
// a user type is answered. The resolver and the lowerer both ask here, so they
// make the same decision (OPERATOR_OVERLOADING_DIP §5.4, §5.5).
#pragma once

#include "frontend/ast.h"
#include "frontend/token.h"
#include "semantic/symbol_table.h"

#include <optional>
#include <string>

namespace azora {

/**
 * [expr]'s literal kind when it is an untyped numeric literal - `2`, `-0.5`,
 * `(3)` - and none otherwise.
 */
std::optional<LiteralOperand> literalOperandOf(const Expr& expr);

/** How a comparison operator on a user type is answered (Kotlin's sealed ComparisonPlan). */
struct ComparisonPlan {
    enum class Kind : uint8_t {
        /** The type declares this operator; call it. */
        Direct,
        /** Call `<=>` and ask its result's [predicate]. */
        Spaceship,
        /** `a != b` where only `==` is declared: `!(a == b)`. */
        NegatedEquals,
    };
    Kind kind = Kind::Direct;
    std::string mangled;
    /** Spaceship only: the `Compare`/`PartialCompare` property that answers the operator. */
    std::string predicate;
};

/**
 * What `left OP right` should do, or none when nothing in this family applies.
 * [typeName] is the left operand's nominal type and [operandKey] the right
 * operand's overload key.
 */
std::optional<ComparisonPlan> comparisonPlan(TokenType op, const std::string& typeName, const std::optional<std::string>& operandKey,
                                             const SymbolTable& table, const std::optional<LiteralOperand>& literal = std::nullopt);

/** The member a *unary* operator is declared under. */
std::optional<std::string> unaryOverloadName(TokenType op);

/** The member name [op] is declared under, for the operators that have one. */
std::optional<std::string> operOverloadMemberName(TokenType op);

}  // namespace azora
