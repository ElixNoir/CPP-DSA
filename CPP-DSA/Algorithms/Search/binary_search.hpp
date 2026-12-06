#pragma once

#include "compare.hpp"

namespace Algorithms::Search {

    template <Comparison COMPARISON = Comparison::LESS_THAN, typename T>
    const T* binary_search(const T* data, std::size_t count, const T& target) {
        const T* base = data;
        while (count > 1) {
            const std::size_t half = count >> 1;
            base += (compare<COMPARISON>(base[half - 1], target)) ? half : 0;
            count -= half;
        }

        return base + (count == 1 && compare<COMPARISON>(*base, target));
    }

}