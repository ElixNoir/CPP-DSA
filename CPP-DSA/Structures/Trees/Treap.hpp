#pragma once

#include <cstdint>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>

#include "General/Collection.hpp"
#include "Lists/Stack.hpp"

namespace DSA {
    template <typename Key, concepts::ContainerPolicy CONTAINER_POLICY = ContainerPolicy<HeapStoragePolicy<>>>
    class Treap {
    public:

#pragma region Definitions

        using INDEX = typename CONTAINER_POLICY::INDEX;

        static constexpr INDEX invalid_index = CONTAINER_POLICY::invalid_index;

        struct Node {
            std::optional<Key> key;
            uint32_t priority{};
            size_t size = 1;
            INDEX left = invalid_index;
            INDEX right = invalid_index;
        };

#pragma endregion

    protected:

#pragma region Properties

        Collection<CONTAINER_POLICY, Node> arena_;
        Stack<CONTAINER_POLICY, INDEX> free_list_;
        INDEX root_ = invalid_index;
        std::mt19937 rng_;

#pragma endregion

#pragma region Methods

        constexpr void ensure_capacity(const size_t required) {
            if (required <= arena_.get_capacity())
                return;
            if constexpr (CONTAINER_POLICY::is_dynamic) {
                size_t capacity = arena_.get_capacity();
                const size_t maximum = CONTAINER_POLICY::maximum_capacity;
                while (capacity < required) {
                    if (capacity > maximum / 2) {
                        capacity = required;
                        break;
                    }
                    capacity = capacity == 0 ? 1 : capacity * 2;
                }
                if (capacity > maximum)
                    throw std::length_error("Treap node capacity exceeded");
                arena_.reserve(static_cast<INDEX>(capacity));
                free_list_.reserve(static_cast<INDEX>(capacity));
            } else
                throw std::length_error("Treap node capacity exceeded");
        }

        constexpr INDEX allocate_node(Key key) {
            const uint32_t priority = rng_();
            if (free_list_.can_pop()) {
                const INDEX index = free_list_.pop();
                Node& node = arena_[index];
                try {
                    node.key.emplace(std::move(key));
                } catch (...) {
                    free_list_.push(index);
                    throw;
                }
                node.priority = priority;
                node.size = 1;
                node.left = invalid_index;
                node.right = invalid_index;
                return index;
            }

            if (arena_.get_size() == invalid_index)
                throw std::length_error("Treap node index capacity exceeded");
            ensure_capacity(static_cast<size_t>(arena_.get_size()) + 1);
            const INDEX index = arena_.get_size();
            std::construct_at(arena_.get_data() + index, Node{std::nullopt, priority});
            try {
                arena_[index].key.emplace(std::move(key));
            } catch (...) {
                std::destroy_at(arena_.get_data() + index);
                throw;
            }
            arena_.set_size(index + 1);
            return index;
        }

        constexpr void deallocate(const INDEX index) {
            arena_[index].key.reset();
            free_list_.push(index);
        }

        [[nodiscard]] constexpr size_t subtree_size(const INDEX index) const noexcept {
            return index == invalid_index ? 0 : arena_[index].size;
        }

        constexpr void update(const INDEX index) noexcept {
            if (index != invalid_index)
                arena_[index].size = 1 + subtree_size(arena_[index].left) + subtree_size(arena_[index].right);
        }

        // Splits `tree` into keys less than `key` and keys greater than or equal to `key`.
        constexpr std::pair<INDEX, INDEX> split(const INDEX tree, const Key& key) {
            if (tree == invalid_index)
                return {invalid_index, invalid_index};

            if (*arena_[tree].key < key) {
                auto [left, right] = split(arena_[tree].right, key);
                arena_[tree].right = left;
                update(tree);
                return {tree, right};
            }

            auto [left, right] = split(arena_[tree].left, key);
            arena_[tree].left = right;
            update(tree);
            return {left, tree};
        }

        // Merges two trees whose keys satisfy max(left) <= min(right).
        constexpr INDEX merge(const INDEX left, const INDEX right) {
            if (left == invalid_index)
                return right;
            if (right == invalid_index)
                return left;

            if (arena_[left].priority > arena_[right].priority) {
                arena_[left].right = merge(arena_[left].right, right);
                update(left);
                return left;
            }

            arena_[right].left = merge(left, arena_[right].left);
            update(right);
            return right;
        }

        constexpr void insert_node(INDEX& tree, const INDEX new_node) {
            if (tree == invalid_index) {
                tree = new_node;
            } else if (arena_[new_node].priority > arena_[tree].priority) {
                auto [left, right] = split(tree, *arena_[new_node].key);
                arena_[new_node].left = left;
                arena_[new_node].right = right;
                tree = new_node;
            } else if (*arena_[new_node].key < *arena_[tree].key) {
                insert_node(arena_[tree].left, new_node);
            } else {
                insert_node(arena_[tree].right, new_node);
            }
            update(tree);
        }

        constexpr bool erase_key(INDEX& tree, const Key& key) {
            if (tree == invalid_index)
                return false;

            if (*arena_[tree].key == key) {
                const INDEX removed = tree;
                tree = merge(arena_[removed].left, arena_[removed].right);
                deallocate(removed);
                return true;
            }

            const bool erased = key < *arena_[tree].key
                ? erase_key(arena_[tree].left, key)
                : erase_key(arena_[tree].right, key);
            if (erased)
                update(tree);
            return erased;
        }

#pragma endregion

    public:

#pragma region Constructors

        Treap() : rng_(std::random_device{}()) {}
        explicit Treap(const uint32_t seed) noexcept : rng_(seed) {}

#pragma endregion

#pragma region Methods

        constexpr void reserve(const size_t capacity) {
            if (capacity > CONTAINER_POLICY::maximum_capacity || capacity > invalid_index)
                throw std::length_error("Treap node capacity exceeded");
            if constexpr (CONTAINER_POLICY::is_dynamic) {
                arena_.reserve(static_cast<INDEX>(capacity));
                free_list_.reserve(static_cast<INDEX>(capacity));
            } else if (capacity > arena_.get_capacity())
                throw std::length_error("Treap node capacity exceeded");
        }

        [[nodiscard]] constexpr size_t size() const noexcept {
            return subtree_size(root_);
        }

        [[nodiscard]] constexpr bool empty() const noexcept {
            return root_ == invalid_index;
        }

        [[nodiscard]] constexpr bool contains(const Key& key) const {
            INDEX current = root_;
            while (current != invalid_index) {
                if (*arena_[current].key == key)
                    return true;
                current = key < *arena_[current].key ? arena_[current].left : arena_[current].right;
            }
            return false;
        }

        // Inserts a key; duplicates are allowed.
        constexpr void insert(Key key) {
            const INDEX index = allocate_node(std::move(key));
            insert_node(root_, index);
        }

        constexpr bool erase(const Key& key) {
            return erase_key(root_, key);
        }

        // Returns the zero-based k-th smallest element.
        [[nodiscard]] constexpr std::optional<Key> find_by_order(size_t order) const {
            if (order >= size())
                return std::nullopt;

            INDEX current = root_;
            while (current != invalid_index) {
                const size_t left_size = subtree_size(arena_[current].left);
                if (order == left_size)
                    return *arena_[current].key;
                if (order < left_size)
                    current = arena_[current].left;
                else {
                    order -= left_size + 1;
                    current = arena_[current].right;
                }
            }
            return std::nullopt;
        }

        // Returns the number of elements strictly less than `key`.
        [[nodiscard]] constexpr size_t order_of_key(const Key& key) const {
            size_t rank = 0;
            INDEX current = root_;
            while (current != invalid_index) {
                if (*arena_[current].key < key) {
                    rank += subtree_size(arena_[current].left) + 1;
                    current = arena_[current].right;
                } else
                    current = arena_[current].left;
            }
            return rank;
        }

#pragma endregion
    };
}