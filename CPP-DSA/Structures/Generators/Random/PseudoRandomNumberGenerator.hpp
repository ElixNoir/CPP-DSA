#pragma once

#include <concepts>
#include <cstdint>

namespace DSA::concepts {

    template <typename T>
    concept PseudoRandomNumberGenerator = requires(T t) {

        { t.next_f32() } -> std::same_as<float>;
        { t.next_f64() } -> std::same_as<double>;
        { t.next_u64() } -> std::same_as<uint64_t>;
        { t.skip_next() };

    };

}
