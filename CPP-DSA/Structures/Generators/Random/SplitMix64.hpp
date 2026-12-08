#pragma once
#include <cstdint>

namespace DSA {

    struct SplitMix64 {

        uint64_t state;

        constexpr uint64_t next() noexcept {
            uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
            z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
            z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
            return z ^ (z >> 31);
        }

    };

}
