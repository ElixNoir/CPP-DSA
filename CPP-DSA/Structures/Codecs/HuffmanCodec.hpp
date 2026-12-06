#pragma once

#include <array>
#include <cstdint>
#include <span>

struct CanonicalCode {

    uint32_t bits = 0;   // Right-aligned canonical bit pattern
    uint8_t length = 0;  // Code length in bits (0 = unused symbol)

};

template <size_t MAX_SYMBOLS = 256, size_t MAX_BITS = 16> // (DEFLATE: MAX_BITS = 15)
class HuffmanCodec {
protected:

#pragma region Properties

    std::array<CanonicalCode, MAX_SYMBOLS> codes{};
    std::array<uint8_t, MAX_SYMBOLS> symbols{};
    std::array<uint32_t, MAX_BITS + 1> first_codes{};
    std::array<uint16_t, MAX_BITS + 1> first_symbols{};
    std::array<uint16_t, MAX_BITS + 1> counts{};
    mutable int bit_position = 0;

#pragma endregion

public:

#pragma region Constructor

    // Builds both encoding lookup table and fast decoding tables from bit-lengths
    explicit HuffmanCodec(const std::span<const uint8_t, MAX_SYMBOLS> lengths) noexcept {
        build(lengths);
    }

#pragma endregion

#pragma region Methods

    [[nodiscard]] constexpr static bool can_build(const std::span<const uint8_t, MAX_SYMBOLS> lengths) noexcept {
        for (const uint8_t length : lengths) {
            if (length > MAX_BITS)
                return false;
        }

        return true;
    }

    // Builds both encoding lookup table and fast decoding tables from bit-lengths
    constexpr void build(const std::span<const uint8_t, MAX_SYMBOLS> lengths) noexcept {
        std::array<uint16_t, MAX_BITS + 1> count{};
        for (const uint8_t length : lengths) {
            if (length > 0)
                ++count[length];
        }

        // 1. Compute the first canonical code and starting symbol offset for each bit-length
        uint32_t code = 0;
        uint16_t symbolOffset = 0;
        for (size_t length = 1; length <= MAX_BITS; ++length) {
            code = (code + count[length - 1]) << 1;
            first_codes[length] = code;
            first_symbols[length] = symbolOffset;
            counts[length] = count[length];
            symbolOffset += count[length];
        }

        // 2. Populate sorted symbol array and encoder lookup table
        std::array<uint16_t, MAX_BITS + 1> next_symbol = first_symbols;
        std::array<uint32_t, MAX_BITS + 1> next_code = first_codes;

        for (size_t symbol = 0; symbol < MAX_SYMBOLS; ++symbol) {
            const uint8_t length = lengths[symbol];
            if (length > 0) {
                symbols[next_symbol[length]++] = static_cast<uint8_t>(symbol);
                codes[symbol] = {next_code[length]++, length};
            }
        }
    }

    // Encodes an input span into an MSB-first packed byte stream.
    // Returns the number of bytes written.
    [[nodiscard]] constexpr size_t encode(
        const std::span<const uint8_t> input,
        const std::span<uint8_t> out
    ) const noexcept {
        uint64_t bitBuffer = 0;
        int bitCount = 0;
        size_t index = 0;

        for (uint8_t symbol : input) {
            const auto [bits, length] = codes[symbol];

            bitBuffer = (bitBuffer << length) | bits;
            bitCount += length;

            while (bitCount >= 8) {
                bitCount -= 8;
                out[index++] = static_cast<uint8_t>(bitBuffer >> bitCount);
            }
        }

        // Pad remaining bits in the final byte with trailing zeros.
        if (bitCount > 0)
            out[index++] = static_cast<uint8_t>(bitBuffer << (8 - bitCount));

        return index;
    }

    // Decodes an exact number of symbols from an MSB-first packed bitstream.
    // Caller guarantees sufficient input and output capacity.
    [[nodiscard]] constexpr size_t decode(
        const std::span<const uint8_t> bitstream,
        const size_t symbolCount,
        const std::span<uint8_t> out
    ) const noexcept {
        size_t byteIndex = 0;
        size_t bitPosition = 0;
        size_t index = 0;

        uint32_t code = 0;
        int length = 0;

        auto next_bit = [&]() noexcept -> uint32_t {
            const uint32_t bit = (bitstream[byteIndex] >> (7 - bitPosition)) & 1U;

            if (++bitPosition == 8) {
                bitPosition = 0;
                ++byteIndex;
            }

            return bit;
        };

        while (index < symbolCount) {
            code = (code << 1) | next_bit();
            ++length;
            const uint32_t first = first_codes[length];
            if (const uint32_t num_codes = counts[length]; num_codes && code >= first && code - first < num_codes) {
                out[index++] = symbols[first_symbols[length] + static_cast<uint16_t>(code - first)];
                code = 0;
                length = 0;
            }
        }

        return index;
    }

#pragma endregion

};