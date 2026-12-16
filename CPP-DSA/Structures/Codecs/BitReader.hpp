#pragma once

#include "../Lists/Stack.hpp"

#include <algorithm>
#include <bit>
#include <span>

namespace DSA {

    /// @brief Reads variable-width values from a byte span using a little-endian bit buffer.
    class BitReader {
    protected:

#pragma region Properties

        const std::byte* data = nullptr;
        const std::byte* end = nullptr;
        uint64_t bit_buffer = 0;
        uint32_t bit_count = 0;

#pragma endregion

        constexpr void refill_slow() noexcept {
            while (bit_count <= 56 && data < end) {
                bit_buffer |= static_cast<uint64_t>(std::to_integer<uint8_t>(*data++)) << bit_count;
                bit_count += 8;
            }
        }

    public:

#pragma region Constructors

        constexpr explicit BitReader(const std::span<const std::byte> source) noexcept
            : data(source.data()), end(source.data() + source.size()) {}

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] uint32_t bits_available() const noexcept { return bit_count; }

#pragma endregion

#pragma region Consume, Peek, Read, & Refill

        // Consumes `count` bits after peeking
        constexpr void consume(const uint32_t count) noexcept {
            require(count <= bit_count);
            bit_buffer >>= count;
            bit_count -= count;
        }

        // Branchless refill: guarantees >= 56 bits in bit_buf when >= 8 bytes remain
        constexpr void refill() noexcept {
            if (end - data >= 8) [[likely]] {
                uint64_t chunk = 0;
                std::copy_n(data, sizeof(chunk), reinterpret_cast<std::byte*>(&chunk));
                if constexpr (std::endian::native == std::endian::big)
                    chunk = std::byteswap(chunk);
                bit_buffer |= chunk << bit_count;
                data += (63 - bit_count) >> 3;
                bit_count |= 56; // Sets bit_count_ to [56..63]
            } else
                refill_slow();
        }

        // Returns the next `count` bits without advancing the stream (1 <= count <= 56)
        [[nodiscard]] constexpr uint64_t peek(const uint32_t count) const noexcept {
            require(count > 0 && count <= 56 && count <= bit_count);
            return bit_buffer & ((1ULL << count) - 1);
        }

        // Convenience helper: peek + consume in one call
        [[nodiscard]] constexpr uint64_t read(const uint32_t count) noexcept {
            refill();
            const uint64_t value = peek(count);
            consume(count);
            return value;
        }

#pragma endregion

#pragma endregion

    };

}