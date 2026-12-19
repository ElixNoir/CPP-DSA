#pragma once

#include "compare.hpp"
#include "Memory/swap.hpp"

namespace Algorithms::Sorting {
    /// @details Space Complexity: O(1)
    /// @details Time Complexity: O(n^2)
    /// @details Runtime requirements(s): *(@p begin...@p end) is not undefined behavior
    /// @details Runtime suggestion(s): @p end - @p begin >= 2.
    template<bool ASCENDING = true, DSA::concepts::Comparable T>
        requires std::is_swappable_v<T>
    constexpr static void rank_sort(T *const begin, T *const end)
        noexcept (std::is_nothrow_swappable_v<T>) {
        for (T *cursor = begin; cursor != end; ++cursor) {
            T *rank = begin;

            for (T *other = begin; other != end; ++other)
                rank += compare<ASCENDING>(*other, *cursor);

            swap(*cursor, *rank);
        }
    }

    /// @details Space Complexity: O(1)
    /// @details Time Complexity: O(n^2)
    /// @details Runtime requirements(s): *(@p begin...@p end) is not undefined behavior
    /// @details Runtime suggestion(s): @p end - @p begin >= 2.
    template<bool ASCENDING = true, DSA::concepts::Comparable T>
        requires std::is_swappable_v<T>
    constexpr static void rank_sort(T *const begin, const size_t count)
        noexcept (std::is_nothrow_swappable_v<T>) {
        rank_sort<ASCENDING, T>(begin, begin + count);
    }

    /// @details Space Complexity: O(1)
    /// @details Time Complexity: O(n^2)
    /// @details Runtime requirements(s): *(@p begin...@p end) is not undefined behavior
    /// @details Runtime suggestion(s): @p end - @p begin >= 2.
    template<bool ASCENDING = true, DSA::concepts::Comparable T>
        requires std::is_swappable_v<T>
    constexpr static void rank_sort_duplicated(T *const begin, T *const end)
        noexcept (std::is_nothrow_swappable_v<T>) {
        for (T *cursor = begin; cursor != end; ++cursor) {
            T &data = *cursor;
            while (true) {
                T *rank = begin;

                for (T *other = begin; other != end; ++other) {
                    const T &otherValue = *other;
                    if (compare<ASCENDING>(otherValue, data) || (otherValue == data) & (other < cursor))
                        ++rank;
                }

                if (rank == cursor)
                    break;

                swap(data, *rank);
            }
        }
    }

    /// @details Space Complexity: O(1)
    /// @details Time Complexity: O(n^2)
    /// @details Runtime requirements(s): *(@p begin...@p end) is not undefined behavior
    /// @details Runtime suggestion(s): @p end - @p begin >= 2.
    template<bool ASCENDING = true, DSA::concepts::Comparable T>
        requires std::is_swappable_v<T>
    constexpr static void rank_sort(T *const begin, const size_t count)
        noexcept (std::is_nothrow_swappable_v<T>) {
        rank_sort_duplicated<ASCENDING, T>(begin, begin + count);
    }
}
