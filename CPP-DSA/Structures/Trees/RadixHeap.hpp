#pragma once

#include "Lists/Stack.hpp"
#include "Miscellaneous/Bitmask.hpp"

#include <array>
#include <limits>
#include <utility>

namespace DSA {

	/// @brief A monotone integer priority queue using logarithmic radix buckets.
    template <concepts::ContainerPolicy CONTAINER_POLICY, std::unsigned_integral KEY = uint64_t, std::unsigned_integral VALUE = uint32_t>
    class RadixHeap { // TODO
    public:

#pragma region Definitions

        using INDEX = promoted_t<typename CONTAINER_POLICY::INDEX>;

        using Entry = std::pair<KEY, VALUE>;
        using Bucket = Stack<CONTAINER_POLICY, Entry>;

        constexpr static bool is_nothrow_expand = [] {
            if constexpr (Bucket::is_dynamic)
                return noexcept(std::declval<Bucket&>().expand());
            else
                return true;
        }();

#pragma endregion

    protected:

#pragma region Properties

        KEY last_deleted_key = 0;
        size_t size = 0;
        Bitmask<> tracked{ 0 };
        std::array<Bucket, 65> buckets{};

#pragma endregion

#pragma region Methods

        [[nodiscard]] constexpr size_t bucket_index_of(const KEY key) const noexcept {
            return static_cast<size_t>(std::bit_width(key ^ last_deleted_key));
        }

#pragma endregion

    public:

#pragma region Methods

#pragma region Checks

        [[nodiscard]] constexpr bool is_empty() const noexcept { return size == 0; }

#pragma endregion

#pragma region Getters

        [[nodiscard]] constexpr Bucket& get_bucket_from(const uint64_t key) noexcept {
            return buckets[bucket_index_of(key)];
        }

        [[nodiscard]] constexpr const Bucket& get_bucket_from(const uint64_t key) const noexcept {
            return buckets[bucket_index_of(key)];
        }

        [[nodiscard]] constexpr size_t get_size() const noexcept { return size; }

#pragma endregion

        /// @details Assumes that every entry moves to a smaller bucket index, meaning always destination != index.
        [[nodiscard]] constexpr Entry pop() noexcept {
            require(!is_empty());
            if (buckets[0].is_empty()) {
                const INDEX index = tracked.index_of_trailing_one();
                require(index != tracked.bit_count);

                KEY newLastDeletedKey = std::numeric_limits<KEY>::max();
                // TODO: entry can be a pair but I feel dirty using it
                for (const Entry& entry : buckets[index])
                    if (entry.first < newLastDeletedKey)
                        newLastDeletedKey = entry.first;
                last_deleted_key = newLastDeletedKey;

                for (const auto& entry : buckets[index]) {
                    const INDEX destination = bucket_index_of(entry.first);
                    if (buckets[destination].is_empty()) // Alternatively, track which destination buckets have received entries during redistribution?
                        tracked.set(destination);
                    buckets[destination].push(entry);
                }

                buckets[index].empty();
                tracked.reset(index);
            }

            const Entry top = buckets[0].pop();
            --size;

            if (buckets[0].is_empty())
                tracked.reset(0);

            return top;
        }

        [[nodiscard]] constexpr bool can_push(const KEY key, const VALUE vertex) const noexcept {
            return key >= last_deleted_key;
        }

        constexpr void push(const KEY key, const VALUE vertex)
            noexcept (is_nothrow_expand && std::is_nothrow_constructible_v<Entry, KEY, VALUE>) {
            require(can_push(key, vertex));

            const INDEX index = bucket_index_of(key);
            Bucket& bucket = buckets[index];
            if constexpr (bucket.is_dynamic)
                if (!bucket.can_push())
                    bucket.expand();
            bucket.emplace(key, vertex);
            tracked.set(index);

            ++size;
        }

#pragma region Testing

        [[nodiscard]] static bool run_tests()
            requires (!CONTAINER_POLICY::is_dynamic)
        {
            RadixHeap heap;
            heap.push(1, 10);
            heap.push(3, 30);
            heap.push(2, 20);
            heap.push(3, 31);
            if (heap.get_size() != 4 || heap.is_empty() || !heap.can_push(3, 32)
                || !heap.can_push(1, 11) || heap.get_bucket_from(1).get_size() != 1)
                return false;

            if (heap.pop() != Entry{ 1, 10 } || heap.pop() != Entry{ 2, 20 })
                return false;
            const Entry firstThree = heap.pop();
            const Entry secondThree = heap.pop();
            if (firstThree.first != 3 || secondThree.first != 3
                || firstThree.second + secondThree.second != 61)
                return false;
            if (heap.get_size() != 0 || !heap.is_empty() || heap.can_push(2, 22))
                return false;

            heap.push(4, 40);
            return heap.pop() == Entry{ 4, 40 } && heap.is_empty();
        }

#pragma endregion

#pragma endregion

    };

}
