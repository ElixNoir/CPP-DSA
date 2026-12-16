#pragma once

#include "../General/Collection.hpp"
#include "../General/Iterator.hpp"

#include <bit>
#include <initializer_list>

namespace DSA {

	/// @brief Stores prefix sums and supports logarithmic point updates and range queries.
	template <concepts::ContainerPolicy CONTAINER_POLICY>
	class FenwickTree : public Collection<CONTAINER_POLICY, uintmax_t> {
	public:

#pragma region Definitions

		using Base = Collection<CONTAINER_POLICY, uintmax_t>;
		using typename Base::INDEX;
		using typename Base::T;

		constexpr static T bit_count = std::numeric_limits<T>::digits;
		constexpr static T bit_shift = std::bit_width(bit_count - 1);

		constexpr static bool is_dynamic = Base::is_dynamic;

#pragma endregion

#pragma region Constructors & Destructors

		constexpr FenwickTree(std::initializer_list<T> initializerList) noexcept : Base(initializerList.size() + 1) {
			build(initializerList.begin(), static_cast<INDEX>(initializerList.size()));
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr FenwickTree(ITERATOR iterator, INDEX count) noexcept : Base(count + 1) {
			build(iterator, count);
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void build(ITERATOR iterator) noexcept {
			build(iterator, Base::get_size());
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void build(ITERATOR iterator, const INDEX count) noexcept {
			require(count < Base::get_capacity());
			Base::zero();
			Base::set_size(count);

			for (INDEX index = 1; index <= count; ++index, ++iterator)
				Base::get(index) = *iterator;

			for (INDEX index = 1; index <= count; ++index) {
				const INDEX parentIndex = index + (index & -index);
				if (parentIndex <= count)
					Base::get(parentIndex) += Base::get(index);
			}
		}

		constexpr void build_ones(const INDEX length) noexcept {
			require(length < Base::get_capacity());
			Base::zero();
			Base::set_size(length);
			for (INDEX index = 1; index <= length; ++index)
				Base::get(index) = index & -index;
		}

#pragma endregion

#pragma region Methods

#pragma region Lower Bound & Upper Bound

		[[nodiscard]] constexpr INDEX lower_bound(const T target) const noexcept {
			INDEX index = 0;
			T sum{};

			const INDEX size = Base::get_size();
			for (auto step = static_cast<INDEX>(std::bit_floor(size)); step > 0; step >>= 1) {
				const INDEX next = index + step;
				if (next <= size && sum + Base::get(next) < target) {
					index = next;
					sum += Base::get(next);
				}
			}

			return index;
		}

		[[nodiscard]] constexpr INDEX upper_bound(const T target) const noexcept {
			INDEX index = 0;
			T sum{};

			const INDEX size = Base::get_size();
			for (auto step = static_cast<INDEX>(std::bit_floor(size)); step > 0; step >>= 1) {
				const INDEX next = index + step;
				if (next <= size && sum + Base::get(next) <= target) {
					index = next;
					sum += Base::get(next);
				}
			}

			return index;
		}

#pragma endregion

#pragma region Mutation

		[[nodiscard]] constexpr bool can_set_value(const INDEX index) const noexcept {
			return index < Base::get_size();
		}

		constexpr void set_value(const INDEX index, const T data) noexcept {
			require(can_set_value(index));
			const T oldValue = range_sum(index, index + 1);
			const INDEX size = Base::get_size();
			const T delta = data >= oldValue ? data - oldValue : oldValue - data;
			INDEX treeIndex = index + 1;
			while (treeIndex <= size) {
				if (data >= oldValue)
					Base::get(treeIndex) += delta;
				else
					Base::get(treeIndex) -= delta;
				treeIndex += treeIndex & -treeIndex;
			}
		}

		constexpr void update(const INDEX index, const T delta) noexcept {
			require(index < Base::get_size());
			const INDEX size = Base::get_size();
			for (INDEX treeIndex = index + 1; treeIndex <= size; treeIndex += treeIndex & -treeIndex)
				Base::get(treeIndex) += delta;
		}

#pragma endregion

#pragma region Queries

		[[nodiscard]] constexpr T prefix_sum(INDEX index) const noexcept {
			require(index <= Base::get_size());
			T sum{};
			while (index > 0) {
				sum += Base::get(index);
				index -= index & -index;
			}

			return sum;
		}

		[[nodiscard]] constexpr T range_sum(const INDEX left, const INDEX right) const noexcept {
			require(left <= right && right <= Base::get_size());
			return prefix_sum(right) - prefix_sum(left);
		}

		[[nodiscard]] constexpr T total_sum() const noexcept {
			return prefix_sum(Base::get_size());
		}

#pragma endregion

		[[nodiscard]] static bool run_tests() {
			const T values[]{ 1, 2, 3, 4, 5 };
			FenwickTree tree(values, 5);
			if (tree.total_sum() != 15 || tree.prefix_sum(3) != 6 || tree.range_sum(1, 4) != 9
				|| tree.lower_bound(7) != 3 || tree.upper_bound(6) != 3)
				return false;

			tree.update(2, 2);
			if (tree.total_sum() != 17 || tree.range_sum(2, 3) != 5)
				return false;

			tree.set_value(1, 1);
			if (tree.total_sum() != 16 || tree.prefix_sum(2) != 2)
				return false;

			tree.build_ones(5);
			return tree.total_sum() == 5 && tree.range_sum(1, 4) == 3;
		}

#pragma endregion

	};

}