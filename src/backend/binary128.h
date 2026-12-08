// The binary128 value nearest a decimal literal, read from the literal's own
// digits, correctly rounded (ties to even).
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace azora {
namespace Binary128 {

/** The two 64-bit words of a binary128 value. */
struct Bits {
    int64_t high = 0;
    int64_t low = 0;
};

/** [text] as binary128, or none when it is not a decimal float literal. */
std::optional<Bits> encode(const std::string& text);

}  // namespace Binary128
}  // namespace azora
