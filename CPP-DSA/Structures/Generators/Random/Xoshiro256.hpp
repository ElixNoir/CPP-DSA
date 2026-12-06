#pragma once

#include <cstdint>

namespace DSA {

    struct Xoshiro256 {

        uint64_t s[4];

        constexpr static uint64_t rotl(const uint64_t value, const uint32_t k) noexcept {
            return (value << k) | (value >> (64 - k));
        }

        // Generates a 64-bit uniform random integer
        constexpr uint64_t next() noexcept {
            const uint64_t result = rotl(s[1] * 5, 7) * 9;
            const uint64_t t = s[1] << 17;

            s[2] ^= s[0];
            s[3] ^= s[1];
            s[1] ^= s[2];
            s[0] ^= s[3];

            s[2] ^= t;
            s[3] = rotl(s[3], 45);

            return result;
        }

    };

}