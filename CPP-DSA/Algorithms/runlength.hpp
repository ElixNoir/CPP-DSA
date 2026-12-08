#pragma once

#include "Miscellaneous/SIMD.hpp"

#include <emmintrin.h>
#include <bit>

namespace Algorithms {

    [[nodiscard]] inline size_t runlength(
        const char* data,
        const size_t length,
        const char value
    ) noexcept {
        size_t offset = 0;

        if constexpr (has_sse2) {
            const __m128i target = _mm_set1_epi8(value);

            while (length - offset >= 16) {
                const __m128i block = _mm_loadu_si128(reinterpret_cast<const __m128i*>(data + offset));
                const __m128i matches = _mm_cmpeq_epi8(block, target);
                if (const auto mask = static_cast<unsigned>(_mm_movemask_epi8(matches)); mask != 0xFFFF)
                    return offset + std::countr_one(mask);

                offset += 16;
            }

            while (offset < length && data[offset] == value)
                ++offset;
        }
        else {
            while (offset < length && data[offset] == value)
                ++offset;
        }

        return offset;
    }

}