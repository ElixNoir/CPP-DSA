#pragma once

#include "../../Structures/General/Comparable.hpp"
#include "../../Structures/General/Iterator.hpp"

namespace Algorithms::Sorting {

    /// @details Runtime requirements(s): *(@p begin...@p end) is not undefined behavior
    template <DSA::concepts::Comparable T, DSA::concepts::InputIterator<T> ITERATOR>
    [[nodiscard]] constexpr bool is_sorted(ITERATOR begin, ITERATOR end) noexcept {
        if (begin == end)
            return true;

        ITERATOR previous = begin++;
        while (begin != end) {
            if (*begin < *previous)
                return false;

            previous = begin++;
        }

        return true;
    }

}
