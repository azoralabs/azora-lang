// The UTF-8 runtime of the LLVM target, as LLVM IR text.
//
// A native `String` is NUL-terminated UTF-8 and a `Char` a Unicode code point
// (`i32`); length, indexing, slicing and searching count code points. The text
// is kept exactly as written: core() is returned with its common indent
// removed, and each bridges() body is trimmed where it is used.
#pragma once

#include "base/ordered.h"

#include <string>

namespace azora {
namespace LlvmUtf8Runtime {

/** The panic a slice outside its string prints, as the interpreter words it. */
inline const char* const SUBSTRING_FAIL = "panic: substring %d..<%d out of bounds for size %d\n";

/** The helpers every code-point operation uses, with the common indent removed. */
const std::string& core();

/** The string bridges, each over core(): code points in, code points out (bodies untrimmed). */
const OrderedMap<std::string, std::string>& bridges();

}  // namespace LlvmUtf8Runtime
}  // namespace azora
