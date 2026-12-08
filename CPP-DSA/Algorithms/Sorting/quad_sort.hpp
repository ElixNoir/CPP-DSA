#pragma once

#include "../compare.hpp"
#include "../Memory/swap.hpp"

namespace Algorithms {

    /// @details Runtime requirement(s): data + (0...3) is not undefined behavior
    template <bool ASCENDING = true, typename T>
    constexpr void sort4(T* const data)
        noexcept (std::is_nothrow_swappable_v<T> && noexcept(compare<ASCENDING, T>(*data, *data)))
    {
        constexpr auto c = compare<ASCENDING, T>;
        swap_if<c>(data[0], data[1]);
        swap_if<c>(data[2], data[3]);
        swap_if<c>(data[0], data[2]);
        swap_if<c>(data[1], data[3]);
        swap_if<c>(data[1], data[2]);
    }

}