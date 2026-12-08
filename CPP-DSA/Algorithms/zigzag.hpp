#pragma once

#include <cstdint>
#include <cstddef>
#include <immintrin.h>

namespace Algorithms {

    // Maps zigzag position [0..63] -> row-major 8x8 index [0..63]
    constexpr uint8_t ZIGZAG_ORDER[] = {
        0,  1,  8, 16,  9,  2,  3, 10,
       17, 24, 32, 25, 18, 11,  4,  5,
       12, 19, 26, 33, 40, 48, 41, 34,
       27, 20, 13,  6,  7, 14, 21, 28,
       35, 42, 49, 56, 57, 50, 43, 36,
       29, 22, 15, 23, 30, 37, 44, 51,
       58, 59, 52, 45, 38, 31, 39, 46,
       53, 60, 61, 54, 47, 55, 62, 63
    };

    // Example: Constructing z0 = [r0[0], r0[1], r1[0], r2[0], r1[1], r0[2], r0[3], r1[2]]
    // Only touches r0, r1, and r2:
    inline __m256 build_z0(const __m256 r0, const __m256 r1, const __m256 r2) noexcept {
        // Route r0 elements (0, 1, 2, 3) into slots (0, 1, 5, 6)
        __m256 p0 = _mm256_permutevar8x32_ps(r0, _mm256_setr_epi32(0, 1, 0, 0, 0, 2, 3, 0));
        // Route r1 elements (0, 1, 2) into slots (2, 4, 7)
        __m256 p1 = _mm256_permutevar8x32_ps(r1, _mm256_setr_epi32(0, 0, 0, 0, 1, 0, 0, 2));
        // Route r2 element (0) into slot (3)
        __m256 p2 = _mm256_permutevar8x32_ps(r2, _mm256_setr_epi32(0, 0, 0, 0, 0, 0, 0, 0));

        // Blend: mask bit 1 selects second operand
        auto b01 = _mm256_blend_ps(p0, p1, 0b10010100); // slots 2, 4, 7 from r1
        return _mm256_blend_ps(b01, p2, 0b00001000); // slot 3 from r2
    }

    // Reorders 64 int16_t values (4 x __m256i rows, 16 elements per register) into zigzag order
    inline void zigzag8x8_epi16(__m256i& v0, __m256i& v1, __m256i& v2, __m256i& v3) noexcept {
        alignas(32) int16_t input[64];
        alignas(32) int16_t output[64];
        _mm256_store_si256(reinterpret_cast<__m256i*>(input), v0);
        _mm256_store_si256(reinterpret_cast<__m256i*>(input + 16), v1);
        _mm256_store_si256(reinterpret_cast<__m256i*>(input + 32), v2);
        _mm256_store_si256(reinterpret_cast<__m256i*>(input + 48), v3);

        for (size_t index = 0; index < 64; ++index)
            output[index] = input[ZIGZAG_ORDER[index]];

        v0 = _mm256_load_si256(reinterpret_cast<const __m256i*>(output));
        v1 = _mm256_load_si256(reinterpret_cast<const __m256i*>(output + 16));
        v2 = _mm256_load_si256(reinterpret_cast<const __m256i*>(output + 32));
        v3 = _mm256_load_si256(reinterpret_cast<const __m256i*>(output + 48));
    }

}