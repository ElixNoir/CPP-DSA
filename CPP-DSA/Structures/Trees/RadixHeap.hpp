#pragma once

#include "Lists/Stack.hpp"
#include "Miscellaneous/Bitmask.hpp"

namespace DSA {

    template <concepts::ContainerPolicy CONTAINER_POLICY, std::unsigned_integral KEY = uint64_t, std::unsigned_integral VALUE = uint32_t>
    class RadixHeap { // TODO
    public:

#pragma region Definitions

        using INDEX = promoted_t<typename CONTAINER_POLICY::INDEX>;

        using Entry = std::pair<KEY, uint32_t>;
        using Bucket = Stack<CONTAINER_POLICY, Entry>;

#pragma endregion

    protected:

#pragma region Properties

        KEY last_deleted_key = 0;
        size_t size = 0;
        Bitmask<> tracked{};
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
            if (buckets[0].is_empty()) {
                const INDEX index = tracked.index_of_trailing_one();
                assert(index != tracked.bit_count, "All buckets are empty");

                KEY newLastDeletedKey = std::numeric_limits<KEY>::max();
                for (const auto& [key] : buckets[index])
                    if (key < newLastDeletedKey)
                        newLastDeletedKey = key;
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
            return key >= last_deleted_key && vertex < bucket_index_of(last_deleted_key);
        }

        constexpr void push(const KEY key, const VALUE vertex) noexcept {
            assert(key >= last_deleted_key, "'key'<'last_deleted_key'");
            assert(vertex < bucket_index_of(last_deleted_key), "'vertex'<'bucket_index_of(last_deleted_key)'");

            const INDEX index = bucket_index_of(key);
            Bucket& bucket = buckets[index];
            if constexpr (bucket.is_dynamic)
                if (!bucket.can_push())
                    bucket.expand();
            bucket.emplace(key, vertex);
            tracked.set(index);

            ++size;
        }

#pragma endregion

    };

}
