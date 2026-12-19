#pragma once

#include <iterator>

#include "binary_search.hpp"
#include "Debug.hpp"
#include "Stack.hpp"

namespace Algorithms::Sorting {
    namespace internal {
        template<std::random_access_iterator ITERATOR>
        struct InPlaceMergeSortStackFrame {
            ITERATOR begin;
            ITERATOR end;
            ITERATOR middle;
            uint8_t stage = 0;
        };

        template<typename T>
        struct MergeSortStackFrame {
            T* begin;
            size_t count{};
            T* buffer;
            size_t mid{};
            bool intoBuffer{};
            uint8_t stage = 0;
        };
    }

    /// @details Space Complexity: O(1)
    /// @details Time Complexity: O(n*log^2(n))
    template<std::random_access_iterator ITERATOR, typename CONTAINER_POLICY>
    constexpr void inplace_merge_sort(
        ITERATOR begin,
        ITERATOR end,
        DSA::Stack<CONTAINER_POLICY, internal::InPlaceMergeSortStackFrame<ITERATOR> > &recursionStack
    )
        noexcept (noexcept(rotate(begin, 0, 1))) {
        using StackFrame = internal::InPlaceMergeSortStackFrame<ITERATOR>;

        require(std::distance(begin, end) > 1);

        recursionStack.emplace(StackFrame{.begin = begin, .end = end});
        while (!recursionStack.is_empty()) {
            if (StackFrame &frame = recursionStack.top(); frame.stage == 0) {
                const auto distance = frame.end - frame.begin;
                if (distance <= 1) {
                    recursionStack.pop();
                    continue;
                }

                frame.middle = frame.begin + distance / 2;
                frame.stage = 1;

                recursionStack.emplace(StackFrame{
                    .begin = const_cast<const ITERATOR>(frame.begin),
                    .end = const_cast<const ITERATOR>(frame.middle)
                });
            } else if (frame.stage == 1) {
                frame.stage = 2;

                recursionStack.emplace(StackFrame{
                    .begin = const_cast<const ITERATOR>(frame.middle),
                    .end = const_cast<const ITERATOR>(frame.end)
                });
            } else {
                ITERATOR mergeBegin = frame.begin, mergeMiddle = frame.middle, mergeEnd = frame.end;
                while (mergeBegin != mergeMiddle && mergeMiddle != mergeEnd) {
                    // Advance until finding an element out of order
                    mergeBegin = Search::upper_bound(mergeBegin, mergeMiddle, *mergeMiddle);
                    if (mergeBegin == mergeMiddle)
                        break;

                    ITERATOR rightBelonging = Search::lower_bound(mergeMiddle, mergeEnd, *mergeBegin);
                    rotate(mergeBegin, mergeMiddle, rightBelonging); // Rotate the out-of-order block into place

                    // Update iterators to reflect the shifted subranges
                    auto moved = std::distance(mergeMiddle, rightBelonging);
                    mergeBegin += moved + 1;
                    mergeMiddle = rightBelonging;
                }

                recursionStack.remove();
            }
        }
    }

    /// @details Space Complexity: O(1)
    /// @details Time Complexity: O(n*log^2(n))
    template<std::random_access_iterator ITERATOR, typename CONTAINER_POLICY>
    constexpr void inplace_merge_sort(
        ITERATOR begin,
        const size_t count,
        DSA::Stack<CONTAINER_POLICY, internal::InPlaceMergeSortStackFrame<ITERATOR> > &recursionStack
    )
        noexcept (noexcept(inplace_merge_sort(begin, begin + count, recursionStack))) {
        require(count > 1);

        inplace_merge_sort(begin, begin + count, recursionStack);
    }

    /// @details Space Complexity: O(n)
    /// @details Time Complexity: O(n*log(n))
    template<typename T, typename CONTAINER_POLICY>
    constexpr void merge_sort(
        T *const begin,
        const size_t count,
        T *const buffer,
        DSA::Stack<CONTAINER_POLICY, internal::MergeSortStackFrame<T> > &recursionStack
    )
        noexcept (std::is_nothrow_move_constructible_v<T>) {
        using StackFrame = internal::MergeSortStackFrame<T>;

        require(count > 1);

        std::fill_n(buffer, count);

        std::copy_n(begin, count, buffer); // Seed the buffer so base-case leaves are valid
        recursionStack.emplace(StackFrame{
            begin, count, buffer, 0, false
        });
        while (!recursionStack.is_empty()) {
            if (StackFrame &frame = recursionStack.top(); frame.stage == 0) {
                if (frame.count <= 1) {
                    if (frame.intoBuffer && frame.count == 1)
                        frame.buffer[0] = std::move(frame.begin[0]);

                    recursionStack.pop();
                    continue;
                }

                frame.mid = frame.count >> 1;
                frame.stage = 1;

                recursionStack.emplace(StackFrame{
                    frame.begin,
                    frame.mid,
                    frame.buffer,
                    0,
                    !frame.intoBuffer
                });
            } else if (frame.stage == 1) {
                frame.stage = 2;

                recursionStack.emplace(StackFrame{
                    frame.begin + frame.mid,
                    frame.count - frame.mid,
                    frame.buffer + frame.mid,
                    0,
                    !frame.intoBuffer
                });
            } else {
                T *const destination = frame.intoBuffer ? frame.buffer : frame.begin;
                T *const source = frame.intoBuffer ? frame.begin : frame.buffer;

                size_t i = 0;
                size_t j = frame.mid;
                size_t k = 0;

                while (i < frame.mid && j < frame.count) {
                    if (source[i] <= source[j])
                        destination[k++] = std::move(source[i++]);
                    else
                        destination[k++] = std::move(source[j++]);
                }

                if (i < frame.mid)
                    std::move(source + i, source + frame.mid, destination + k);
                else if (j < frame.count)
                    std::move(source + j, source + frame.count, destination + k);

                recursionStack.pop();
            }
        }

        std::destroy_n(buffer, count);
    }

    /// @details Space Complexity: O(n)
    /// @details Time Complexity: O(n*log(n))
    template<std::random_access_iterator ITERATOR, typename CONTAINER_POLICY>
    constexpr void merge_sort(
        ITERATOR begin,
        ITERATOR end,
        DSA::Stack<CONTAINER_POLICY, internal::InPlaceMergeSortStackFrame<ITERATOR> > &recursionStack
    )
        noexcept (noexcept(std::distance(begin, end))
            && noexcept(merge_sort(begin, std::distance(begin, end), recursionStack))) {
        merge_sort(begin, std::distance(begin, end), recursionStack);
    }
}