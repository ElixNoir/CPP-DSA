#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>

namespace DSA {
    
    class SHA256 {
    public:
    
        using Word = std::uint32_t;
        using Digest = std::array<Word, 8>;

    protected:
    
        constexpr static std::array<Word, 64> K = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5,
            0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
            0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
            0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
            0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
            0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
            0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5,
            0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
            0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
        };

        constexpr static Digest INITIAL = {
            0x6a09e667, 0xbb67ae85,
            0x3c6ef372, 0xa54ff53a,
            0x510e527f, 0x9b05688c,
            0x1f83d9ab, 0x5be0cd19
        };

        [[nodiscard]] constexpr static Word load_be(const std::uint8_t* data) noexcept {
            return (static_cast<Word>(data[0]) << 24) |
                   (static_cast<Word>(data[1]) << 16) |
                   (static_cast<Word>(data[2]) << 8)  |
                    static_cast<Word>(data[3]);
        }

        [[nodiscard]] constexpr static Word sigma0(const Word value) noexcept {
            return std::rotr(value, 7) ^
                   std::rotr(value, 18) ^
                   (value >> 3);
        }

        [[nodiscard]] constexpr static Word sigma1(const Word value) noexcept {
            return std::rotr(value, 17) ^
                   std::rotr(value, 19) ^
                   (value >> 10);
        }

        [[nodiscard]] constexpr static Word Sigma0(const Word value) noexcept {
            return std::rotr(value, 2) ^
                   std::rotr(value, 13) ^
                   std::rotr(value, 22);
        }

        [[nodiscard]] constexpr static Word Sigma1(const Word value) noexcept {
            return std::rotr(value, 6) ^
                   std::rotr(value, 11) ^
                   std::rotr(value, 25);
        }

        [[nodiscard]] constexpr static Word Ch(const Word x, const Word y, const Word z) noexcept {
            return (x & y) ^ (~x & z);
        }

        [[nodiscard]] constexpr static Word Maj(const Word x, const Word y, const Word z) noexcept {
            return (x & y) ^ (x & z) ^ (y & z);
        }

        static void compress(Digest& state, const std::uint8_t* const block) noexcept {
            std::array<Word, 64> w;

            // Initial 16 message schedule words.
            for (std::size_t i = 0; i < 16; ++i)
                w[i] = load_be(block + i * 4);

            // Expand the message schedule.
            for (std::size_t i = 16; i < 64; ++i) {
                w[i] = sigma1(w[i - 2]) +
                       w[i - 7] +
                       sigma0(w[i - 15]) +
                       w[i - 16];
            }

            Word a = state[0];
            Word b = state[1];
            Word c = state[2];
            Word d = state[3];
            Word e = state[4];
            Word f = state[5];
            Word g = state[6];
            Word h = state[7];

            // 64 compression rounds.
            for (std::size_t index = 0; index < 64; ++index) {
                const Word t1 = h + Sigma1(e) + Ch(e, f, g) + K[index] + w[index];
                const Word t2 = Sigma0(a) + Maj(a, b, c);

                h = g;
                g = f;
                f = e;
                e = d + t1;
                d = c;
                c = b;
                b = a;
                a = t1 + t2;
            }

            // Accumulate the working variables.
            state[0] += a;
            state[1] += b;
            state[2] += c;
            state[3] += d;
            state[4] += e;
            state[5] += f;
            state[6] += g;
            state[7] += h;
        }

    public:
        
        // Precondition: input.size() <= UINT64_MAX / 8.
        [[nodiscard]] static Digest hash(const std::span<const std::uint8_t> input) noexcept {
            Digest state = INITIAL;

            std::size_t offset = 0;

            // Process complete 512-bit blocks.
            while (input.size() - offset >= 64) {
                compress(state, input.data() + offset);
                offset += 64;
            }

            // Remaining bytes and padding.
            std::array<std::uint8_t, 128> tail{};

            const std::size_t remaining = input.size() - offset;

            for (std::size_t index = 0; index < remaining; ++index)
                tail[index] = input[offset + index];

            tail[remaining] = 0x80;

            // One or two final blocks.
            const std::size_t padded_size = remaining < 56 ? 64 : 128;

            // Original message length in bits, big-endian.
            const std::uint64_t bit_length = input.size() << 3;

            for (std::size_t i = 0; i < 8; ++i)
                tail[padded_size - 1 - i] = static_cast<std::uint8_t>(bit_length >> (i * 8));

            compress(state, tail.data());

            if (padded_size == 128)
                compress(state, tail.data() + 64);

            return state;
        }
        
    };
    
}