#pragma once

#include "compare.hpp"

namespace Algorithms::Search {

    /// @details Runtime requirements(s): @p *(data + (0...count)) is not undefined behavior
    /// @details Runtime suggestion(s): count > 1
    template <Comparison COMPARISON = Comparison::LESS_THAN, typename T>
    constexpr T& binary_search(const T* data, size_t count, const T& target)
        noexcept (noexcept(compare<COMPARISON>(*data, target)))
    {
        while (count > 1) {
            const size_t half = count >> 1;
            data += compare<COMPARISON>(data[half - 1], target) ? half : 0;
            count -= half;
        }

        return *(data + (count == 1 && compare<COMPARISON>(*data, target)));
    }

    template <typename T>
    constexpr T& lower_bound(const T* const data, const size_t count, const T& target)
        noexcept (noexcept(binary_search<Comparison::LESS_THAN>(data, count, target)))
    {
        return binary_search<Comparison::LESS_THAN>(data, count, target);
    }

    template <typename T>
    constexpr T& upper_bound(const T* const data, const size_t count, const T& target)
        noexcept (noexcept(binary_search<Comparison::LESS_THAN_OR_EQUAL>(data, count, target)))
    {
        return binary_search<Comparison::LESS_THAN_OR_EQUAL>(data, count, target);
    }

}