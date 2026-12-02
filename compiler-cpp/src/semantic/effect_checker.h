// Semantic pass 5 - classifies each function
// as pure or impure (calls to unknown functions, storage exchanges, and impurity
// propagated through the call graph).
#pragma once

#include "frontend/ast.h"

#include <string>
#include <vector>

namespace azora {
namespace EffectChecker {

enum class Effect : uint8_t { PURE, IMPURE };

inline const char* name(Effect effect) { return effect == Effect::PURE ? "PURE" : "IMPURE"; }

/** A function and its inferred effect classification. */
struct EffectInfo {
    std::string functionName;
    Effect effect = Effect::PURE;
};

struct EffectResult {
    std::vector<EffectInfo> effects;
    std::vector<std::string> errors;
};

EffectResult check(const Program& program);

}  // namespace EffectChecker
}  // namespace azora
