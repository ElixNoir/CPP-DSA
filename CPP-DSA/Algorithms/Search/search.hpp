#pragma once

#include <algorithm>
#include <cstdint>
#include <immintrin.h>

#include "Miscellaneous/SIMD.hpp"

namespace Algorithms {

#pragma region Has Zero

    [[nodiscard]] constexpr bool has_zero(const uintmax_t chunk) noexcept {
        return ((chunk - 0x0101010101010101ULL) & ~chunk & 0x8080808080808080ULL) != 0;
    }

    [[nodiscard]] constexpr bool has_zero(const char* begin, const char* const end) noexcept {
        constexpr auto chunkSize = sizeof(uintmax_t);
        const char* const chunkEnd = end - ((end - begin) % chunkSize);
        for (; begin != chunkEnd; begin += chunkSize) {
            uintmax_t chunk{};
            std::copy_n(begin, chunkSize, reinterpret_cast<char*>(&chunk));
            if (has_zero(chunk))
                return true;
        }
        for (; begin != end; ++begin)
            if (*begin == '\0')
                return true;
        return false;
    }

    [[nodiscard]] constexpr bool has_zero(const char* const data, const size_t count) noexcept {
        return has_zero(data, data + count);
    }

#pragma endregion

#pragma region Has Byte

    [[nodiscard]] constexpr int has_byte(const __m128i chunk, const __m128i broadcastedByte) noexcept {
        return _mm_movemask_epi8(_mm_cmpeq_epi8(chunk, broadcastedByte));
    }

    [[nodiscard]] constexpr int has_byte(const __m256i chunk, const __m256i broadcastedByte) noexcept {
        return _mm256_movemask_epi8(_mm256_cmpeq_epi8(chunk, broadcastedByte));
    }

    [[nodiscard]] constexpr __mmask64 has_byte(const __m512i chunk, const __m512i broadcastedByte) noexcept {
        return _mm512_cmpeq_epi8_mask(chunk, broadcastedByte);
    }

#pragma endregion

#pragma region Has Character

    [[nodiscard]] constexpr bool has_character(const char* data, const size_t count, const char character) noexcept {
        size_t index = 0;

        if constexpr (has_avx512bw) {
            const __m512i broadcastedByte = _mm512_set1_epi8(character);
            for (; index + 64 <= count; index += 64)
                if (has_byte(_mm512_loadu_si512(data + index), broadcastedByte))
                    return true;

            if (index < count)
                if (const __mmask64 tail_mask = (1ULL << (count - index)) - 1;
                    _mm512_mask_cmpeq_epi8_mask(tail_mask, _mm512_maskz_loadu_epi8(tail_mask, data + index), broadcastedByte) != 0)
                    return true;

            return false;
        }
        else if constexpr (has_avx2) {
            const __m256i broadcastedByte = _mm256_set1_epi8(character);
            for (; index + 32 <= count; index += 32)
                if (has_byte(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(data + index)), broadcastedByte))
                    return true;
        }
        else if constexpr (has_sse2) {
            const __m128i broadcastedByte = _mm_set1_epi8(character);
            for (; index + 16 <= count; index += 16)
                if (has_byte(_mm_loadu_si128(reinterpret_cast<const __m128i*>(data + index)), broadcastedByte))
                    return true;
        }

        for (; index < count; ++index)
            if (data[index] == character)
                return true;

        return false;
    }

#pragma endregion

}
