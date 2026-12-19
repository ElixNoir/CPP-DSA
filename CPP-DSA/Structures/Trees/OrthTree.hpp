#pragma once

#include <array>
#include <cstddef>
#include <concepts>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "../General/Collection.hpp"
#include "../Lists/Stack.hpp"
#include "../Miscellaneous/Bounds2.hpp"
#include "../Miscellaneous/Bounds3.hpp"
#include "../Miscellaneous/Vector2.hpp"
#include "../Miscellaneous/Vector3.hpp"

namespace DSA {
    template <typename VECTOR, std::unsigned_integral INDEX_>
    struct Entry {
        using INDEX = INDEX_;

        VECTOR pos;
        INDEX id;
    };

    template <typename ENTRY, size_t CAPACITY>
    struct OrthTreeNode {
        using INDEX = typename ENTRY::INDEX;

        INDEX firstChild = std::numeric_limits<INDEX>::max();
        INDEX firstOverflow = std::numeric_limits<INDEX>::max();
        INDEX lastOverflow = std::numeric_limits<INDEX>::max();
        uint8_t count = 0;
        std::array<ENTRY, CAPACITY> items{};

        [[nodiscard]] constexpr bool isLeaf() const noexcept {
            return firstChild == std::numeric_limits<INDEX>::max();
        }
    };

    template <concepts::ContainerPolicy CONTAINER_POLICY = ContainerPolicy<HeapStoragePolicy<>>,
              typename SCALAR = float, size_t MAXIMUM_ENTRIES = 8,
              uint32_t MAXIMUM_DEPTH = 10, size_t DIMENSIONS = 2>
        requires (DIMENSIONS == 2 || DIMENSIONS == 3)
    class Orthtree : public Collection<CONTAINER_POLICY,
        OrthTreeNode<Entry<std::conditional_t<DIMENSIONS == 2, Vector2<SCALAR>, Vector3<SCALAR>>,
                           typename CONTAINER_POLICY::INDEX>, MAXIMUM_ENTRIES>> {
        static_assert(MAXIMUM_ENTRIES > 0 && MAXIMUM_ENTRIES <= std::numeric_limits<uint8_t>::max());

    public:

#pragma region Definitions

        using ENTRY = Entry<std::conditional_t<DIMENSIONS == 2, Vector2<SCALAR>, Vector3<SCALAR>>,
                            typename CONTAINER_POLICY::INDEX>;
        using T = OrthTreeNode<ENTRY, MAXIMUM_ENTRIES>;
        using Base = Collection<CONTAINER_POLICY, T>;
        using INDEX = typename CONTAINER_POLICY::INDEX;
        using Bounds = std::conditional_t<DIMENSIONS == 2, Bounds2<SCALAR>, Bounds3<SCALAR>>;
        using Vector = std::conditional_t<DIMENSIONS == 2, Vector2<SCALAR>, Vector3<SCALAR>>;
        static constexpr INDEX invalid_index = std::numeric_limits<INDEX>::max();

        struct OverflowEntry {
            ENTRY value{};
            INDEX next = invalid_index;
        };

        using OverflowStorage = Stack<CONTAINER_POLICY, OverflowEntry>;
        using OverflowFreeList = Stack<CONTAINER_POLICY, INDEX>;

        static constexpr size_t children_count = size_t{1} << DIMENSIONS;

#pragma endregion

    protected:

#pragma region Properties

        Bounds root_;
        OverflowStorage overflow_entries_;
        OverflowFreeList free_overflow_entries_;

#pragma endregion

#pragma region Methods

        static constexpr INDEX checked_initial_capacity(const size_t capacity) {
            if (capacity == 0 || capacity > std::numeric_limits<INDEX>::max())
                throw std::length_error("Invalid Orthtree initial capacity");
            return static_cast<INDEX>(capacity);
        }

        [[nodiscard]] static constexpr SCALAR midpoint(const SCALAR minimum, const SCALAR maximum) noexcept {
            return minimum + (maximum - minimum) / SCALAR{2};
        }

        [[nodiscard]] static constexpr size_t child_index(const Bounds& bounds, const Vector& point) noexcept {
            size_t index = point.x >= midpoint(bounds.minimums.x, bounds.maximums.x) ? 1 : 0;
            index |= (point.y >= midpoint(bounds.minimums.y, bounds.maximums.y) ? 1 : 0) << 1;
            if constexpr (DIMENSIONS == 3)
                index |= (point.z >= midpoint(bounds.minimums.z, bounds.maximums.z) ? 1 : 0) << 2;
            return index;
        }

        [[nodiscard]] static constexpr Bounds child_bounds(const Bounds& bounds, const size_t index) noexcept {
            Bounds child = bounds;
            const SCALAR middle_x = midpoint(bounds.minimums.x, bounds.maximums.x);
            const SCALAR middle_y = midpoint(bounds.minimums.y, bounds.maximums.y);
            if (index & 1)
                child.minimums.x = middle_x;
            else
                child.maximums.x = middle_x;
            if (index & 2)
                child.minimums.y = middle_y;
            else
                child.maximums.y = middle_y;
            if constexpr (DIMENSIONS == 3) {
                const SCALAR middle_z = midpoint(bounds.minimums.z, bounds.maximums.z);
                if (index & 4)
                    child.minimums.z = middle_z;
                else
                    child.maximums.z = middle_z;
            }
            return child;
        }

        constexpr void ensure_capacity(const size_t required) {
            if (required <= Base::get_capacity())
                return;

            if constexpr (Base::is_dynamic) {
                size_t capacity = Base::get_capacity();
                const size_t maximum = Base::maximum_capacity;
                while (capacity < required) {
                    if (capacity > maximum / 2) {
                        capacity = required;
                        break;
                    }
                    capacity = capacity == 0 ? 1 : capacity * 2;
                }
                if (capacity > maximum || capacity > std::numeric_limits<INDEX>::max())
                    throw std::length_error("Orthtree node capacity exceeded");
                Base::reserve(static_cast<INDEX>(capacity));
            } else {
                throw std::length_error("Orthtree storage capacity exceeded");
            }
        }

        constexpr void ensure_overflow_capacity() {
            if (overflow_entries_.can_push())
                return;

            if constexpr (CONTAINER_POLICY::is_dynamic) {
                const size_t current = overflow_entries_.get_capacity();
                const size_t maximum = CONTAINER_POLICY::maximum_capacity;
                if (current >= maximum)
                    throw std::length_error("Orthtree overflow capacity exceeded");
                const size_t next = current == 0 ? 1 : current > maximum / 2 ? maximum : current * 2;
                overflow_entries_.reserve(static_cast<INDEX>(next));
                free_overflow_entries_.reserve(static_cast<INDEX>(next));
            } else
                throw std::length_error("Orthtree overflow capacity exceeded");
        }

        constexpr void append_overflow(T& node, const ENTRY& entry) {
            INDEX overflow_index;
            if (free_overflow_entries_.can_pop()) {
                overflow_index = free_overflow_entries_.pop();
                overflow_entries_[overflow_index].value = entry;
                overflow_entries_[overflow_index].next = invalid_index;
            } else {
                ensure_overflow_capacity();
                overflow_index = overflow_entries_.get_size();
                overflow_entries_.push(OverflowEntry{entry, invalid_index});
            }

            if (node.firstOverflow == invalid_index)
                node.firstOverflow = overflow_index;
            else
                overflow_entries_[node.lastOverflow].next = overflow_index;
            node.lastOverflow = overflow_index;
        }

        constexpr INDEX allocate_children(const INDEX parent_index) {
            const size_t old_size = Base::get_size();
            if (old_size > std::numeric_limits<INDEX>::max() - children_count)
                throw std::length_error("Orthtree node index capacity exceeded");
            ensure_capacity(old_size + children_count);

            const auto first_child = static_cast<INDEX>(old_size);
            size_t constructed = 0;
            try {
                for (; constructed < children_count; ++constructed)
                    std::construct_at(Base::get_data() + old_size + constructed);
            } catch (...) {
                while (constructed > 0)
                    std::destroy_at(Base::get_data() + old_size + --constructed);
                throw;
            }

            Base::set_size(static_cast<INDEX>(old_size + children_count));
            Base::get(parent_index).firstChild = first_child;
            return first_child;
        }

        constexpr void insert_impl(const INDEX node_index, const Bounds& bounds, const ENTRY& entry, const uint32_t depth) {
            if (Base::get(node_index).isLeaf()) {
                if (Base::get(node_index).count < MAXIMUM_ENTRIES || depth >= MAXIMUM_DEPTH) {
                    if (T& node = Base::get(node_index); node.count < MAXIMUM_ENTRIES)
                        node.items[node.count++] = entry;
                    else
                        append_overflow(node, entry);
                    return;
                }
                subdivide(node_index, bounds, depth);
            }

            const size_t child = child_index(bounds, entry.pos);
            const INDEX first_child = Base::get(node_index).firstChild;
            insert_impl(first_child + static_cast<INDEX>(child), child_bounds(bounds, child), entry, depth + 1);
        }

        constexpr void subdivide(const INDEX node_index, const Bounds& bounds, const uint32_t depth) {
            const auto items = Base::get(node_index).items;
            const uint8_t item_count = Base::get(node_index).count;
            const INDEX first_overflow = Base::get(node_index).firstOverflow;
            const INDEX first_child = allocate_children(node_index);
            Base::get(node_index).count = 0;
            Base::get(node_index).firstOverflow = invalid_index;
            Base::get(node_index).lastOverflow = invalid_index;

            for (uint8_t index = 0; index < item_count; ++index)
                insert_impl(first_child + static_cast<INDEX>(child_index(bounds, items[index].pos)),
                            child_bounds(bounds, child_index(bounds, items[index].pos)), items[index], depth + 1);
            INDEX overflow_index = first_overflow;
            while (overflow_index != invalid_index) {
                const INDEX next = overflow_entries_[overflow_index].next;
                const ENTRY entry = overflow_entries_[overflow_index].value;
                free_overflow_entries_.push(overflow_index);
                const size_t child = child_index(bounds, entry.pos);
                insert_impl(first_child + static_cast<INDEX>(child), child_bounds(bounds, child), entry, depth + 1);
                overflow_index = next;
            }
        }

        template <std::output_iterator<INDEX> ITERATOR>
        constexpr void query_impl(const INDEX node_index, const Bounds& bounds, const Bounds& range, ITERATOR& output) const {
            if (!bounds.intersects(range))
                return;

            const T& node = Base::get(node_index);
            if (node.isLeaf()) {
                for (uint8_t index = 0; index < node.count; ++index)
                    if (range.contains(node.items[index].pos))
                        *output++ = node.items[index].id;
                INDEX overflow_index = node.firstOverflow;
                while (overflow_index != invalid_index) {
                    const OverflowEntry& entry = overflow_entries_[overflow_index];
                    if (range.contains(entry.value.pos))
                        *output++ = entry.value.id;
                    overflow_index = entry.next;
                }
                return;
            }

            for (size_t child = 0; child < children_count; ++child)
                query_impl(node.firstChild + static_cast<INDEX>(child), child_bounds(bounds, child), range, output);
        }

#pragma endregion

    public:

#pragma region Constructors

        constexpr explicit Orthtree(const Bounds root_bounds,
                                    const size_t initial_capacity = CONTAINER_POLICY::maximum_capacity < 1024
                                        ? CONTAINER_POLICY::maximum_capacity : 1024)
            : Base(checked_initial_capacity(initial_capacity)), root_(root_bounds),
              overflow_entries_(checked_initial_capacity(initial_capacity)),
              free_overflow_entries_(checked_initial_capacity(initial_capacity)) {
            std::construct_at(Base::get_data());
            Base::set_size(1);
        }

#pragma endregion

#pragma region Methods

        constexpr void insert(const Vector& point, const INDEX index) {
            if (root_.contains(point))
                insert_impl(0, root_, ENTRY{.pos = point, .id = index}, 0);
        }

        template <std::output_iterator<INDEX> ITERATOR>
        constexpr void queryRange(const Bounds& range, ITERATOR output) const {
            query_impl(0, root_, range, output);
        }

        [[nodiscard]] constexpr const Bounds& get_bounds() const noexcept {
            return root_;
        }

#pragma endregion
    };

    template <concepts::ContainerPolicy CONTAINER_POLICY = ContainerPolicy<HeapStoragePolicy<>>,
              typename SCALAR = float, size_t MAXIMUM_ENTRIES = 8,
              uint32_t MAXIMUM_DEPTH = 10, size_t DIMENSIONS = 2>
    using OrthTree = Orthtree<CONTAINER_POLICY, SCALAR, MAXIMUM_ENTRIES, MAXIMUM_DEPTH, DIMENSIONS>;
}
