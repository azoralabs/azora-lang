// Port of semantic/StepText.kt: a `for` header's step as its source wrote it,
// for the messages about it (RANGE_DIP §6). Literals, names, negation, member
// reads and calls are spelled out; anything else is `…`.
#pragma once

#include "frontend/ast.h"

#include <string>

namespace azora {

std::string stepText(const Expr& expr);

}  // namespace azora
