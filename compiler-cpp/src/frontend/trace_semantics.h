// The semantics of `trace` bodies.
#pragma once

#include "base/failure.h"
#include "frontend/ast.h"

namespace azora {

/** Replaces free uses of a trace body's implicit `it` receiver. */
Expr bindTraceReceiver(Arena& arena, const Expr& expr, const Expr& receiver);

}  // namespace azora
