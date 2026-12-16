#pragma once

#include "../General/Collection.hpp"

#include <bit>
#include <functional>
#include <memory>
#include <utility>

namespace DSA {

	/**
	 * @brief An iterative segment tree for associative range aggregation.
	 *
	 * @tparam CONTAINER_POLICY Storage policy for tree nodes.
	 * @tparam T Value type; its destructor must not throw.
	 * @tparam MERGE Callable that combines two values.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T, typename MERGE = std::plus<T>>
		requires std::is_nothrow_destructible_v<T>
	class SegmentTree : public Collection<CONTAINER_POLICY, T> {
	public:

#pragma region Definitions

		using Base = Collection<CONTAINER_POLICY, T>;
		using typename Base::INDEX;

#pragma endregion

	private:

#pragma region Properties

		const T identity;
		const size_t element_count;
		const size_t leaf_count;
		MERGE merge_operation;

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr T merge(const T& left, const T& right) const
			noexcept(noexcept(std::invoke(merge_operation, left, right)))
		{
			return std::invoke(merge_operation, left, right);
		}

		[[nodiscard]] constexpr static size_t storage_size(const size_t count) noexcept {
			return std::bit_ceil(count == 0 ? size_t{1} : count) << 1;
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		SegmentTree(const T& newIdentity, const size_t count, MERGE operation = MERGE{})
		noexcept (noexcept(Base(storage_size(count)))
			&& std::is_nothrow_copy_constructible_v<T>
			&& std::is_nothrow_move_constructible_v<MERGE>)
		: Base(storage_size(count)), identity(newIdentity), element_count(count),
		  leaf_count(std::bit_ceil(count == 0 ? size_t{1} : count)), merge_operation(std::move(operation)) {
			T* const data = Base::get_data();
			const size_t size = storage_size(count);
			for (size_t index = 0; index < size; ++index) {
				std::construct_at(data + index, identity);
				Base::set_size(static_cast<INDEX>(index + 1));
			}
		}

#pragma endregion

#pragma region Methods

#pragma region Getters

		/// @brief Returns the identity element used for empty query partitions.
		[[nodiscard]] constexpr T get_identity() const noexcept (std::is_nothrow_copy_constructible_v<T>) {
			return identity;
		}

#pragma endregion

#pragma region Mutation

		/// @brief Replaces one input value and recomputes its ancestors.
		constexpr void update(size_t index, const T& value)
			noexcept (std::is_nothrow_copy_assignable_v<T>
				&& noexcept(merge(std::declval<const T&>(), std::declval<const T&>())))
		{
			require(index < element_count);

			index += leaf_count;

			T* const data = Base::get_data();
			data[index] = value;
			while (index > 1) {
				index >>= 1;
				data[index] = merge(data[index << 1], data[(index << 1) | 1]);
			}
		}

#pragma endregion

#pragma region Queries

		/// @brief Aggregates the inclusive input range [@p left, @p right].
		[[nodiscard]] constexpr T query(size_t left, size_t right) const
			noexcept (std::is_nothrow_copy_constructible_v<T>
				&& std::is_nothrow_copy_assignable_v<T>
				&& noexcept(merge(std::declval<const T&>(), std::declval<const T&>())))
		{
			require(left <= right && right < element_count);

			T resultLeft = identity;
			T resultRight = resultLeft;

			left += leaf_count;
			right += leaf_count + 1;

			const T* const data = Base::get_data();
			while (left < right) {
				if (left & 1)
					resultLeft = merge(resultLeft, data[left++]);

				if (right & 1)
					resultRight = merge(data[--right], resultRight);

				left >>= 1;
				right >>= 1;
			}

			return merge(resultLeft, resultRight);
		}

#pragma endregion

#pragma region Testing

		[[nodiscard]] static bool run_tests()
			requires (Base::is_dynamic && std::default_initializable<T>
				&& requires(const T& left, const T& right) {
					T{ 1 };
					{ left + right } -> std::convertible_to<T>;
				})
		{
			const T values[]{ T{ 1 }, T{ 2 }, T{ 3 }, T{ 4 }, T{ 5 } };
			SegmentTree tree(T{}, 5);
			for (size_t index = 0; index < 5; ++index)
				tree.update(index, values[index]);
			if (tree.query(0, 4) != T{ 15 } || tree.query(1, 3) != T{ 9 } || tree.query(2, 2) != T{ 3 })
				return false;

			tree.update(2, T{ 7 });
			return tree.query(0, 4) == T{ 19 } && tree.query(1, 3) == T{ 13 };
		}

#pragma endregion

		/*
		Point accumulation
		Point assignment
		Range query
		Root aggregate query
		*/

		// Persistent/Sparse/Dual/Beats/2D/Lazy (?)

#pragma endregion

	};

}