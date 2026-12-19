#pragma once

#include <algorithm>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#include "General/Collection.hpp"
#include "Lists/Stack.hpp"
#include "Utilities/Debug.hpp"

namespace DSA {
    template <typename T, concepts::ContainerPolicy CONTAINER_POLICY = ContainerPolicy<HeapStoragePolicy<>>>
        requires std::is_nothrow_destructible_v<T>
    class HashedArrayTree : public Collection<CONTAINER_POLICY, T> {
    public:

#pragma region Definitions

        using Base = Collection<CONTAINER_POLICY, T>;
        using typename Base::INDEX;
        using InlineValues = Stack<CONTAINER_POLICY, T>;

        constexpr static bool is_dynamic = CONTAINER_POLICY::is_dynamic;

#pragma endregion

    protected:

#pragma region Properties

        // Both the leaf size and directory size are powers of two.
        size_t power = 1;
        size_t size_ = 0;
        std::vector<std::vector<T>> directions;
        InlineValues values;

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr size_t leaf_capacity() const noexcept {
            return size_t{1} << power;
        }

        [[nodiscard]] constexpr size_t dir_capacity() const noexcept {
            return size_t{1} << power;
        }

        [[nodiscard]] constexpr size_t maximum_capacity() const noexcept {
            return size_t{1} << (2 * power);
        }

        [[nodiscard]] constexpr size_t leaf_mask() const noexcept {
            return leaf_capacity() - 1;
        }

#pragma endregion

        void ensure_directory() {
            if (directions.empty())
                directions.resize(dir_capacity());
        }

        void expand() requires CONTAINER_POLICY::is_dynamic {
            constexpr size_t maximum_power = std::min(std::numeric_limits<size_t>::digits / 2 - 1,
                std::numeric_limits<INDEX>::digits - 1);
            if (power >= maximum_power)
                throw std::length_error("HashedArrayTree capacity exceeded");

            const size_t old_power = power;
            const size_t old_leaf_capacity = leaf_capacity();
            const size_t new_power = old_power + 1;
            const size_t new_leaf_capacity = size_t{1} << new_power;
            const size_t new_dir_capacity = new_leaf_capacity;
            std::vector<std::vector<T>> new_dir(new_dir_capacity);

            for (size_t index = 0; index < size_; ++index) {
                const size_t new_leaf_index = index >> new_power;
                if (new_dir[new_leaf_index].empty())
                    new_dir[new_leaf_index].reserve(new_leaf_capacity);

                T& old_value = directions[index >> old_power][index & (old_leaf_capacity - 1)];
                new_dir[new_leaf_index].emplace_back(std::move_if_noexcept(old_value));
            }

            directions = std::move(new_dir);
            power = new_power;
        }

#pragma endregion

    public:

#pragma region Constructors

        HashedArrayTree() : Base() {
            if constexpr (CONTAINER_POLICY::is_dynamic)
                directions.resize(dir_capacity());
        }

        HashedArrayTree(const HashedArrayTree&) = delete;

        HashedArrayTree(HashedArrayTree&& other)
            noexcept (std::is_nothrow_move_constructible_v<T>)
            : Base(), power(other.power_), directions(std::move(other.dir_)) {
            if constexpr (CONTAINER_POLICY::is_dynamic)
                size_ = std::exchange(other.size_, 0);
            else {
                for (size_t index = 0; index < other.size_; ++index)
                    values.push(std::move(other.inline_values_[static_cast<INDEX>(index)]));
                size_ = other.size_;
                if (other.size_ != 0)
                    other.inline_values_.remove_many(static_cast<INDEX>(other.size_));
                other.size_ = 0;
            }
        }

#pragma endregion

#pragma region Destructors

        constexpr ~HashedArrayTree() noexcept {
            clear();
        }

#pragma endregion

#pragma region Assignment

        HashedArrayTree& operator=(const HashedArrayTree&) = delete;

        constexpr HashedArrayTree& operator=(HashedArrayTree&& other)
            noexcept (std::is_nothrow_move_constructible_v<T>) {
            if (this != &other) {
                clear();
                power = other.power_;
                directions = std::move(other.dir_);
                if constexpr (CONTAINER_POLICY::is_dynamic)
                    size_ = std::exchange(other.size_, 0);
                else {
                    size_ = 0;
                    for (size_t index = 0; index < other.size_; ++index) {
                        values.push(std::move(other.inline_values_[static_cast<INDEX>(index)]));
                        ++size_;
                    }
                    if (other.size_ != 0)
                        other.inline_values_.remove_many(static_cast<INDEX>(other.size_));
                    other.size_ = 0;
                }
            }
            return *this;
        }

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr size_t capacity() const noexcept {
            if constexpr (CONTAINER_POLICY::is_dynamic)
                return maximum_capacity();
            else
                return values.get_capacity();
        }

#pragma endregion

#pragma region Operators

        constexpr T& operator[](const size_t index) noexcept {
            require(index < size_);
            if constexpr (CONTAINER_POLICY::is_dynamic)
                return directions[index >> power][index & leaf_mask()];
            else
                return values[static_cast<INDEX>(index)];
        }

        constexpr const T& operator[](const size_t index) const noexcept {
            require(index < size_);
            if constexpr (CONTAINER_POLICY::is_dynamic)
                return directions[index >> power][index & leaf_mask()];
            else
                return values[static_cast<INDEX>(index)];
        }

#pragma endregion

        [[nodiscard]] constexpr bool can_emplace(const INDEX count = 1) const noexcept {
            return Base::can_add(count);
        }

        template <typename... Args>
        constexpr T& emplace(Args&&... args) {
            if constexpr (!CONTAINER_POLICY::is_dynamic) {
                if (size_ >= values.get_capacity())
                    throw std::length_error("HashedArrayTree inline capacity exceeded");
                values.emplace(std::forward<Args>(args)...);
                ++size_;
                return values.peek();
            } else {
                ensure_directory();
                if (size_ == maximum_capacity())
                    expand();

                const size_t leaf_index = size_ >> power;
                const size_t element_index = size_ & leaf_mask();
                std::vector<T>& leaf = directions[leaf_index];
                if (leaf.empty())
                    leaf.reserve(leaf_capacity());

                leaf.emplace_back(std::forward<Args>(args)...);
                ++size_;
                return leaf[element_index];
            }
        }

        constexpr void push_back(const T& value) { emplace(value); }
        constexpr void push_back(T&& value) { emplace(std::move(value)); }

        constexpr void pop_back() noexcept {
            require(size_ > 0);
            if constexpr (!CONTAINER_POLICY::is_dynamic) {
                values.remove();
                --size_;
            } else {
                --size_;
                const size_t leaf_index = size_ >> power;
                const size_t element_index = size_ & leaf_mask();
                directions[leaf_index].pop_back();

                if (element_index == 0)
                    directions[leaf_index] = {};
            }
        }

        constexpr void clear() noexcept {
            if constexpr (CONTAINER_POLICY::is_dynamic) {
                directions.clear();
                size_ = 0;
            } else {
                if (size_ != 0)
                    values.remove_many(static_cast<INDEX>(size_));
                size_ = 0;
            }
        }

#pragma endregion
    };
}