#pragma once

#include <array>

#include "SplitMix64.hpp"

namespace DSA {

    class Xoshiro256 {
    protected:

#pragma region Properties

        std::array<uint64_t, 4> state;

#pragma endregion

#pragma region Methods

        [[nodiscard]] constexpr static std::array<uint64_t, 4> initialize(const uint64_t seed) noexcept {
            SplitMix64 splitMix{seed};
            return { splitMix.next(), splitMix.next(), splitMix.next(), splitMix.next() };
        }

#pragma endregion

    public:

#pragma region Constructors

        Xoshiro256() noexcept = default;
        
        constexpr explicit Xoshiro256(const uint64_t seed) noexcept : state(initialize(seed)) {}

#pragma endregion

#pragma region Methods

        constexpr float next_f32() noexcept {
            return static_cast<float>(next_u64() >> 40) * 0x1.0p-24f;
        }

        constexpr double next_f64() noexcept {
            return static_cast<double>(next_u64() >> 11) * 0x1.0p-53;
        }

        [[nodiscard]] constexpr uint64_t next_u64() noexcept {
            const uint64_t result = rotl(state[1] * 5, 7) * 9;
            skip_next();
            return result;
        }

        constexpr static uint64_t rotl(const uint64_t value, const uint32_t k) noexcept {
            return (value << k) | (value >> (64 - k));
        }

        constexpr void skip_next() noexcept {
            const uint64_t t = state[1] << 17;

            state[2] ^= state[0];
            state[3] ^= state[1];
            state[1] ^= state[2];
            state[0] ^= state[3];

            state[2] ^= t;
            state[3] = rotl(state[3], 45);
        }

#pragma endregion

    };

}