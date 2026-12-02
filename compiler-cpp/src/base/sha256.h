// SHA-256 (FIPS 180-4), for a package interface's key and its parts' names.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace azora {

struct Sha256 {
    Sha256();

    /** Adds [bytes] to what is hashed. */
    void update(std::string_view bytes);
    /** The digest as lowercase hex; the hash is spent afterwards. */
    std::string hex();

    /** The digest of [bytes] as lowercase hex. */
    static std::string hex(std::string_view bytes);

private:
    void compress();

    uint32_t state[8];
    uint8_t block[64];
    int32_t filled = 0;
    uint64_t length = 0;
};

}  // namespace azora
