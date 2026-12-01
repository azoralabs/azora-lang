// Port of semantic/SignatureAccessChecker.kt: keeps `@SignatureOnly` functions
// out of the bodies a `@DeclaresAccess` decorator marks, transitively.
#pragma once

#include "frontend/ast.h"

#include <string>
#include <vector>

namespace azora {
namespace SignatureAccessChecker {

std::vector<std::string> check(const Program& program);

}  // namespace SignatureAccessChecker
}  // namespace azora
