// The scalar C ABI of `bridge` declarations. Heap aggregates and erased
// values need explicit C adapters.
#pragma once

#include "ir/ir.h"

#include <string>

namespace azora {
namespace NativeAbi {

/** Fails (IllegalState) when a `bridge` signature has a type the C ABI cannot carry. */
void checkSignature(const IrTopLevelExtern& extern_);

/** Fails (IllegalState) when a C callback's signature is not a fixed scalar one. */
void checkCallback(const IrTypeFunction& type);

/** The ABI attribute (`signext `, `zeroext ` or "") a narrow integer needs on declarations, definitions and calls. */
std::string extension(const IrType& type);

}  // namespace NativeAbi
}  // namespace azora
