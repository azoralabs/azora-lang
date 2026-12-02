// Checks and attributes of the scalar C ABI.
#include "backend/native_abi.h"

#include "base/failure.h"

namespace azora {
namespace NativeAbi {

namespace {

void checkType(const IrType& type, const std::string& position, bool result = false, bool callback = false) {
    bool supported = false;
    switch (type.kind()) {
    case IrTypeKind::Integer: {
        int32_t bits = irCast<IrTypeInteger>(type).bits;
        supported = bits == 8 || bits == 16 || bits == 32 || bits == 64;
        break;
    }
    case IrTypeKind::Bool:
    case IrTypeKind::Char:
    case IrTypeKind::ISize:
    case IrTypeKind::USize:
    case IrTypeKind::Float:
    case IrTypeKind::Double:
    case IrTypeKind::String:
    case IrTypeKind::Pointer:
        supported = true;
        break;
    case IrTypeKind::Unit:
        supported = result;
        break;
    case IrTypeKind::Function:
        if (!result && !callback) {
            checkCallback(irCast<IrTypeFunction>(type));
            supported = true;
        }
        break;
    default:
        break;
    }
    if (!supported) {
        fail("LLVM native ABI does not support " + toString(type) + " in " + position +
             "; use scalar values or an explicit pointer and a C layout adapter");
    }
}

}  // namespace

void checkSignature(const IrTopLevelExtern& extern_) {
    for (const auto& [name, type] : extern_.params) checkType(type, "parameter '" + name + "' of '" + extern_.name + "'");
    checkType(extern_.returnType, "return of '" + extern_.name + "'", true);
}

void checkCallback(const IrTypeFunction& type) {
    if (type.variadic || !type.receivers.empty()) fail("LLVM C callbacks require a fixed signature without contextual receivers");
    for (const IrType& param : type.params) checkType(param, "C callback parameter", false, true);
    checkType(type.ret, "C callback return", true, true);
}

std::string extension(const IrType& type) {
    if (const IrTypeInteger* integer = irAs<IrTypeInteger>(type); integer && integer->bits < 32) {
        return integer->isSigned ? "signext " : "zeroext ";
    }
    if (irIs<IrTypeBool>(type) || irIs<IrTypeChar>(type)) return "zeroext ";
    return "";
}

}  // namespace NativeAbi
}  // namespace azora
