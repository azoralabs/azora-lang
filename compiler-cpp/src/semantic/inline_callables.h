// A call that takes an `inline` block,
// used as a statement, replaced by the body it would run.
#pragma once

#include "base/arena.h"
#include "frontend/ast.h"

namespace azora {
namespace InlineCallables {

Program apply(Arena& arena, const Program& program);

}  // namespace InlineCallables
}  // namespace azora
