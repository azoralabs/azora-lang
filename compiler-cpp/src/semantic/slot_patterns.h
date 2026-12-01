// Port of semantic/SlotPatterns.kt: a `when` pattern that destructures a
// variant's payload, `Value.Flag(v)` or `.Flag(v)`. The resolver and the IR
// generator both read patterns through this, so neither binds a payload the
// other ignores.
#pragma once

#include "frontend/ast.h"

#include <optional>
#include <string>
#include <vector>

namespace azora::SlotPatterns {

struct Parts {
    std::string slot;
    std::string variant;
    std::vector<Expr> bindings;
};

/**
 * The slot, variant and binding expressions [pattern] names, or none when it
 * does not destructure. [scrutineeSlot] is the slot the scrutinee holds, which
 * is what a `.Variant(…)` pattern belongs to.
 */
inline std::optional<Parts> parts(const Expr& pattern, const std::optional<std::string>& scrutineeSlot) {
    if (const ExprMethodCall* call = as<ExprMethodCall>(pattern)) {
        if (const ExprIdentifier* target = as<ExprIdentifier>(call->target)) return Parts{target->name, call->name, call->args};
    }
    if (const ExprInferredMember* member = as<ExprInferredMember>(pattern)) {
        if (!member->name.empty() && member->ctorArgs && scrutineeSlot) return Parts{*scrutineeSlot, member->name, *member->ctorArgs};
    }
    return std::nullopt;
}

}  // namespace azora::SlotPatterns
