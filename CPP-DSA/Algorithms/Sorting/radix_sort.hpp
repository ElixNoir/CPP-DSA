#pragma once

#include <bit>
#include <cstdint>
#include <limits>

#include "Debug.hpp"
#include "merge_sort.hpp"
#include "swap.hpp"

namespace Algorithms::Sorting {
    namespace internal {
        template<typename T>
        struct RadixSortStackFrame {
            T *data;
            size_t count;
            int shift;
        };
    }

    template<typename T>
    constexpr auto to_radix_key(const T value) noexcept {
        if constexpr (std::is_same_v<T, bool>) {
            return static_cast<uint8_t>(value ? 1 : 0);
        } else if constexpr (std::unsigned_integral<T>) {
            return value;
        } else if constexpr (std::signed_integral<T>) {
            using UInt = std::make_unsigned_t<T>;
            constexpr UInt sign_bit = UInt{1} << (std::numeric_limits<UInt>::digits - 1);
            return static_cast<UInt>(value) ^ sign_bit;
        } else if constexpr (std::floating_point<T>) {
            static_assert(std::numeric_limits<T>::is_iec559, "Requires IEEE 754 floating-point");
            using UInt = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
            static_assert(sizeof(T) == sizeof(UInt), "Unsupported float width");

            const auto bits = std::bit_cast<UInt>(value);
            constexpr UInt sign_bit = UInt{1} << (std::numeric_limits<UInt>::digits - 1);
            // Negative floats: flip all bits. Positive floats (including +0.0): flip sign bit.
            const UInt mask = (bits & sign_bit) ? ~UInt{0} : sign_bit;
            return bits ^ mask;
        }
    }

    template<typename T>
    constexpr void insertion_sort_radix(T* data, const size_t count) noexcept {
        for (size_t i = 1; i < count; ++i) {
            T value = std::move(data[i]);
            const auto key = to_radix_key(value);
            size_t j = i;
            while (j > 0 && to_radix_key(data[j - 1]) > key) {
                data[j] = std::move(data[j - 1]);
                --j;
            }
            data[j] = std::move(value);
        }
    }

    template<typename T, typename CONTAINER_POLICY>
    constexpr void inplace_radix_sort(
        T *const begin,
        const size_t count,
        DSA::Stack<CONTAINER_POLICY, internal::RadixSortStackFrame<T> > &recursionStack
    )
        noexcept (noexcept(swap(std::declval<T>(), std::declval<T>()))) {
        using StackFrame = internal::RadixSortStackFrame<T>;

        require(count > 1);

        recursionStack.emplace(StackFrame{begin, count, static_cast<int>((sizeof(to_radix_key(T{})) - 1) << 3)});
        while (!recursionStack.is_empty()) {
            const StackFrame frame = recursionStack.top();
            recursionStack.pop();
            if (frame.count <= 32) {
                insertion_sort_radix(frame.data, frame.count);
                continue;
            }

            size_t counts[0x100]{};

            for (size_t index = 0; index < frame.count; ++index)
                ++counts[static_cast<uint8_t>(
                    (to_radix_key(frame.data[index]) >> frame.shift) & 0xFFu)];

            size_t cursors[0x100]{};
            size_t ends[0x100]{};
            size_t total = 0;

            for (size_t bucket = 0; bucket < 0x100; ++bucket) {
                cursors[bucket] = total;
                total += counts[bucket];
                ends[bucket] = total;
            }

            // In-place cycle-swapping (American Flag Sort).
            for (size_t index = 0; index < 0x100; ++index) {
                while (cursors[index] < ends[index]) {
                    const size_t j = cursors[index];
                    const auto targetBucket = static_cast<uint8_t>(
                        (to_radix_key(frame.data[j]) >> frame.shift) & 0xFFu);
                    if (targetBucket == index)
                        ++cursors[index];
                    else
                        swap(frame.data[j], frame.data[cursors[targetBucket]++]);
                }
            }

            if (frame.shift > 0) {
                size_t start = 0;

                for (size_t bucket = 0; bucket < 0x100; ++bucket) {
                    if (const size_t bucketSize = ends[bucket] - start; bucketSize > 1) {
                        recursionStack.emplace(StackFrame{
                            frame.data + start,
                            bucketSize,
                            frame.shift - 8
                        });
                    }

                    start = ends[bucket];
                }
            }
        }
    }

    template<typename T, typename CONTAINER_POLICY>
    constexpr void inplace_radix_sort(
        T* const begin,
        T* const end,
        DSA::Stack<CONTAINER_POLICY, internal::RadixSortStackFrame<T> > &recursionStack
    ) noexcept (noexcept(std::distance(begin, end))
        && noexcept(inplace_radix_sort(begin, std::distance(begin, end), recursionStack))) {
        inplace_radix_sort(begin, std::distance(begin, end), recursionStack);
    }

    template<typename T>
        requires (std::integral<T> || std::floating_point<T>)
    constexpr void radix_sort(T* data, const size_t count, T* buffer)
        noexcept (noexcept(swap(data, buffer))) {
        require(count > 1);

        using Key = decltype(to_radix_key(T{}));
        constexpr size_t passesCount = sizeof(Key);

        std::fill_n(buffer, count);
        for (size_t pass = 0; pass < passesCount; ++pass) {
            const unsigned shift = pass << 3;
            size_t counts[0x100]{};

            for (size_t index = 0; index < count; ++index) {
                const auto byte = static_cast<uint8_t>((to_radix_key(data[index]) >> shift) & 0x100u);
                ++counts[byte];
            }

            size_t offset = 0;
            for (size_t b = 0; b < 0x100; ++b) {
                const size_t c = counts[b];
                counts[b] = offset;
                offset += c;
            }

            // 3. Scatter elements stably into destination buffer
            for (size_t index = 0; index < count; ++index) {
                const auto byte = static_cast<uint8_t>((to_radix_key(data[index]) >> shift) & 0x100u);
                buffer[counts[byte]++] = data[index];
            }

            swap(data, buffer);
        }

        if constexpr (passesCount & 2)
            std::copy_n(data, count, buffer);

        std::destroy_n(buffer, count);
    }

    template<typename T, typename CONTAINER_POLICY>
    constexpr void radix_sort(
        T* const begin,
        T* const end
    ) noexcept (noexcept(std::distance(begin, end))
        && noexcept(radix_sort(begin, std::distance(begin, end)))) {
        radix_sort(begin, std::distance(begin, end));
    }
}
