// The WebAssembly UTF-8 runtime: strings are UTF-8 bytes in linear memory and
// a Char is a code point. core() decodes, measures and encodes; the string
// bridges (`stringLength`, `substring`, `toChars`, ...) are written over it.
#pragma once

#include "base/ordered.h"

#include <string>
#include <string_view>
#include <utility>

namespace azora {
namespace WasmUtf8Runtime {

/** [source] with each `@` read as WAT's `$`: the runtime's text is written with `@`. */
std::string text(std::string_view source);

/** The runtime's global and functions, as the module includes them. */
const std::string& core();

/** Each string bridge's signature and body, over core(), in declaration order. */
const OrderedMap<std::string, std::pair<std::string, std::string>>& bridges();

}  // namespace WasmUtf8Runtime
}  // namespace azora
