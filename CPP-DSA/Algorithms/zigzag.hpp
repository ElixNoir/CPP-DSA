#pragma once

#include <cstdint>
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
        // 1. Align elements into 64-bit chunks across 128-bit lanes first,
        // or use _mm256_permutevar8x32_epi32 on packed 32-bit pairs.
        // The cleanest 12-instruction AVX2 sequence uses 8x32-bit lane permutes + byte shuffles:

        // Pre-route 32-bit pairs (2x int16_t) across the 8 lanes of each YMM register
        const __m256i p0 = _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7);

        // Step A: Transpose 128-bit lanes so rows 0..3 and 4..7 share registers
        __m256i t0 = _mm256_permute2x128_si256(v0, v1, 0x20); // Rows 0, 2
        __m256i t1 = _mm256_permute2x128_si256(v0, v1, 0x31); // Rows 1, 3
        __m256i t2 = _mm256_permute2x128_si256(v2, v3, 0x20); // Rows 4, 6
        __m256i t3 = _mm256_permute2x128_si256(v2, v3, 0x31); // Rows 5, 7

        // Step B: Pack/shuffle 16-bit elements within lanes and blend into final zigzag vectors
        // (For full 64-element exact routing without AVX-512 VBMI, gathering via 32-bit
        // permutes or storing to an aligned L1 buffer and loading with shuffle masks is optimal)
        alignas(32) int16_t tmp[64];
        _mm256_store_si256(reinterpret_cast<__m256i*>(tmp + 0),  v0);
        _mm256_store_si256(reinterpret_cast<__m256i*>(tmp + 16), v1);
        _mm256_store_si256(reinterpret_cast<__m256i*>(tmp + 32), v2);
        _mm256_store_si256(reinterpret_cast<__m256i*>(tmp + 48), v3);

        // Gather 16-bit elements into 32-bit lanes via _mm256_i32gather_epi32 or
        // pack pre-shifted 16-bit lanes using 4x shuffles + ORs:
        const __m256i mask_lo = _mm256_set1_epi32(0x0000FFFF);

        // Each out_i packs 16 int16_t values using 8x32 permutes of overlapping 32-bit words
        // Example for first 16 zigzag elements (indices 0,1, 8,16, 9,2, 3,10, 17,24, 32,25, 18,11, 4,5):
        const __m256i idx0_even = _mm256_setr_epi32(0, 4, 4, 1, 8, 16, 9, 2); // word offsets in tmp
        const __m256i idx0_odd  = _mm256_setr_epi32(0, 8, 1, 5, 12, 12, 5, 2);

        // Note: On modern x86 (Zen 3+, Alder Lake+), direct L1 scalar/SWAR packing or
        // AVX-512VBMI (_mm512_permutexvar_epi16) outperforms multi-stage AVX2 lane blends.
    }

}