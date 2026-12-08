// Number text: the exact spellings the compiler writes and reads (CPP_PORT_PLAN.md §6.7).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace azora {

/** The shortest text that reads back as [d], laid out as `1.0`, `1.0E10`, `1.0E-5`. */
std::string doubleText(double d);

/** The shortest text that reads back as [f], in the same layout. */
std::string floatText(float f);

/**
 * Parses a decimal floating-point literal (digits, `.`, exponent). Fails
 * with NumberFormat `For input string: "s"` for anything it does not accept.
 */
double parseDoubleLiteral(std::string_view s);

/** [s] as a 64-bit integer in [radix], or none when it is not one. */
std::optional<int64_t> toLongOrNull(std::string_view s, int radix);

/** [s] as an unsigned 64-bit integer in [radix] (its bit pattern), or none. */
std::optional<uint64_t> toULongOrNull(std::string_view s, int radix);

/** [s] as a 32-bit integer in [radix], or none when it is not one. */
std::optional<int32_t> toIntOrNull(std::string_view s, int radix);

/** [s] as a 32-bit integer in [radix]; fails with NumberFormat `For input string: "s"` otherwise. */
int32_t parseIntStrict(std::string_view s, int radix);

/** [s] as a 64-bit integer in [radix]; fails with NumberFormat otherwise. */
int64_t parseLongStrict(std::string_view s, int radix);

/** Raw IEEE bits, for dumps. */
uint64_t doubleBits(double d);
uint32_t floatBits(float f);

}  // namespace azora
