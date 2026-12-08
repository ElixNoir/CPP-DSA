#pragma once

#include "../Lists/Stack.hpp"

namespace DSA {

    class BitWriter {
    public:

        using Buffer = Stack<ContainerPolicy<HeapStoragePolicy<>>, std::byte>;

    protected:

#pragma region Properties

        Buffer buffer;
        uint64_t bit_buffer = 0;
        uint32_t bit_count = 0;

#pragma endregion

    public:

#pragma region Constructors

        explicit BitWriter(const size_t reserve_bytes = 1024) {
            buffer.no_move_resize(reserve_bytes);
        }

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr const Buffer& get_buffer() const noexcept { return buffer; }
        [[nodiscard]] constexpr uint64_t get_bit_buffer() const noexcept { return bit_buffer; }
        [[nodiscard]] constexpr uint32_t get_bit_count() const noexcept { return bit_count; }

#pragma endregion

        // Flushes remaining partial byte (zero-padded)
        constexpr void flush_remaining_partial() noexcept {
            if (bit_count > 0) {
                buffer.push(static_cast<std::byte>(bit_buffer & 0xFF));
                bit_buffer = 0;
                bit_count = 0;
            }
        }

        // Writes the lowest `count` bits of `bits` (0 <= count <= 56)
        constexpr void write(const uint64_t bits, const unsigned count) noexcept {
            // Mask out upper garbage bits if caller didn't pre-mask
            const uint64_t mask = (count == 64) ? ~0ULL : ((1ULL << count) - 1);
            bit_buffer |= (bits & mask) << bit_count;
            bit_count += count;

            // Flush full bytes while at least 8 bits are queued
            while (bit_count >= 8) {
                buffer.push(static_cast<std::byte>(bit_buffer & 0xFF));
                bit_buffer >>= 8;
                bit_count -= 8;
            }
        }

#pragma endregion

    };

}
