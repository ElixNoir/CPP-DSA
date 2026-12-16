#pragma once

#include "../General/Collection.hpp"
#include "../../Algorithms/Memory/swap.hpp"

#include <bit>
#include <iostream>
#include <utility>

namespace DSA {

	enum class HeapType : uint8_t {

		BIDIRECTIONAL,
		MAXIMUM,
		MINIMUM

	};

	/**
	 * @brief A binary heap supporting minimum, maximum, or bidirectional heap ordering.
	 *
	 * @tparam CONTAINER_POLICY Storage policy for heap elements.
	 * @tparam T_ Element type; its destructor must not throw.
	 * @tparam HEAP_TYPE Selects the heap ordering.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T_, HeapType HEAP_TYPE = HeapType::MAXIMUM>
		requires std::is_nothrow_destructible_v<T_>
	class Heap : public Collection<CONTAINER_POLICY, T_> {
	public:

#pragma region Definitions

		using Base = Collection<CONTAINER_POLICY, T_>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;

		constexpr static INDEX invalid_index = Base::invalid_index;
		constexpr static bool is_nothrow_comparable = [] {
			if constexpr (HEAP_TYPE == HeapType::BIDIRECTIONAL) {
				return requires(const T& left, const T& right) {
					{ left > right } noexcept -> std::convertible_to<bool>;
					{ left >= right } noexcept -> std::convertible_to<bool>;
					{ left < right } noexcept -> std::convertible_to<bool>;
					{ left <= right } noexcept -> std::convertible_to<bool>;
				};
			}
			else if constexpr (HEAP_TYPE == HeapType::MAXIMUM) {
				return requires(const T& left, const T& right) {
					{ left > right } noexcept -> std::convertible_to<bool>;
					{ left >= right } noexcept -> std::convertible_to<bool>;
				};
			}
			else {
				return requires(const T& left, const T& right) {
					{ left < right } noexcept -> std::convertible_to<bool>;
					{ left <= right } noexcept -> std::convertible_to<bool>;
				};
			}
		}();
		constexpr static bool is_nothrow_heap_operation = std::is_nothrow_swappable_v<T> && is_nothrow_comparable;

#pragma endregion

	protected:

#pragma region Methods

		constexpr bool is_min_level(const INDEX index) const noexcept {
			return ((std::bit_width(INDEX(index + INDEX(1))) - 1) & 1) == 0;
		}

		constexpr INDEX parent_of(const INDEX index) const noexcept { return (index - 1) >> 1; }
		constexpr INDEX left_of(const INDEX index) const noexcept { return (index << 1) + 1; }
		constexpr INDEX right_of(const INDEX index) const noexcept { return (index << 1) + 2; }

		template <bool MAXIMUM>
		constexpr INDEX extreme_descendant(const INDEX index) const noexcept (is_nothrow_comparable) {
			INDEX extreme = index;

			const INDEX size = Base::get_size();
			const INDEX firstChild = left_of(index);
			const INDEX lastChild = right_of(index);
			for (INDEX child = firstChild; child < size && child <= lastChild; ++child) {
				if constexpr (MAXIMUM) {
					if (Base::get(child) > Base::get(extreme))
						extreme = child;
				}
				else {
					if (Base::get(child) < Base::get(extreme))
						extreme = child;
				}

				const INDEX firstGrandchild = left_of(child);
				const INDEX lastGrandchild = right_of(child);

				for (INDEX grandchild = firstGrandchild; grandchild < size && grandchild <= lastGrandchild; ++grandchild) {
					if constexpr (MAXIMUM) {
						if (Base::get(grandchild) > Base::get(extreme))
							extreme = grandchild;
					}
					else {
						if (Base::get(grandchild) < Base::get(extreme))
							extreme = grandchild;
					}
				}
			}

			return extreme;
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		using Base::Base;

#pragma endregion

#pragma region Methods

#pragma region Add & Remove

		/// @brief Adds a copy of @p value while preserving heap ordering.
		constexpr void add(const T& value)
			noexcept (std::is_nothrow_copy_constructible_v<T> && is_nothrow_heap_operation)
		{
			require(Base::can_add());
			const INDEX index = Base::get_size();
			copy_construct_at(Base::get_data() + index, value);
			++Base::size;
			bubble_up(index);
		}

		/// @brief Adds @p value by move while preserving heap ordering.
		constexpr void add(T&& value)
			noexcept (std::is_nothrow_move_constructible_v<T> && is_nothrow_heap_operation)
		{
			require(Base::can_add());
			const INDEX index = Base::get_size();
			move_construct_at(Base::get_data() + index, value);
			++Base::size;
			bubble_up(index);
		}

		template <typename... ARGUMENTS>
		/// @brief Constructs an element in place and restores heap ordering.
		constexpr void emplace(ARGUMENTS&&... arguments)
			noexcept (std::is_nothrow_constructible_v<T, ARGUMENTS...> && is_nothrow_heap_operation)
		{
			require(Base::can_add());
			const INDEX index = Base::get_size();
			construct_at<T>(Base::get_data() + index, std::forward<ARGUMENTS>(arguments)...);
			++Base::size;
			bubble_up(index);
		}

		constexpr void remove(const INDEX index)
			noexcept (is_nothrow_heap_operation)
		{
			require(Base::can_remove());
			require(index < Base::get_size());
			const INDEX lastIndex = Base::get_size() - 1;
			if (index != lastIndex)
				Algorithms::swap(Base::get(index), Base::get(lastIndex));

			destroy_at(Base::get_data() + index);
			--Base::size;
			if (index == lastIndex)
				return;

			if (index != 0) {
				const INDEX parentIndex = parent_of(index);

				if constexpr (HEAP_TYPE == HeapType::BIDIRECTIONAL) {
					if (is_min_level(index)
						? Base::get(index) > Base::get(parentIndex)
						: Base::get(index) < Base::get(parentIndex))
					{
						bubble_up(index);
						return;
					}
				}
				else if constexpr (HEAP_TYPE == HeapType::MAXIMUM) {
					if (Base::get(index) > Base::get(parentIndex)) {
						bubble_up(index);
						return;
					}
				}
				else {
					if (Base::get(index) < Base::get(parentIndex)) {
						bubble_up(index);
						return;
					}
				}
			}

			trickle_down(index);
		}

#pragma endregion

#pragma region Bubble Up & Trickle Down

		constexpr void bubble_up(const INDEX index)
			noexcept (is_nothrow_heap_operation)
		{
			if constexpr (HEAP_TYPE == HeapType::BIDIRECTIONAL) {
				const INDEX parentIndex = parent_of(index);
				if (is_min_level(index)) {
					if (Base::get(index) > Base::get(parentIndex)) {
						Algorithms::swap(Base::get(index), Base::get(parentIndex));
						bubble_up_max(parentIndex);
					}
					else
						bubble_up_min(index);
				}
				else {
					if (Base::get(index) < Base::get(parentIndex)) {
						Algorithms::swap(Base::get(index), Base::get(parentIndex));
						bubble_up_min(parentIndex);
					}
					else
						bubble_up_max(index);
				}
			}
			else if constexpr (HEAP_TYPE == HeapType::MAXIMUM)
				bubble_up_max(index);
			else
				bubble_up_min(index);
		}

		constexpr void bubble_up_max(INDEX index)
			noexcept (is_nothrow_heap_operation)
			requires (HEAP_TYPE == HeapType::BIDIRECTIONAL || HEAP_TYPE == HeapType::MAXIMUM)
		{
			if constexpr (HEAP_TYPE == HeapType::BIDIRECTIONAL) {
				while (index >= 3) {
					const INDEX grandparent = parent_of(parent_of(index));
					if (Base::get(index) <= Base::get(grandparent))
						break;

					Algorithms::swap(Base::get(index), Base::get(grandparent));
					index = grandparent;
				}
			}
			else {
				while (index != 0) {
					const INDEX parentIndex = parent_of(index);
					if (Base::get(parentIndex) >= Base::get(index))
						return;

					Algorithms::swap(Base::get(index), Base::get(parentIndex));
					index = parentIndex;
				}
			}
		}

		constexpr void bubble_up_min(INDEX index)
			noexcept (is_nothrow_heap_operation)
			requires (HEAP_TYPE == HeapType::BIDIRECTIONAL || HEAP_TYPE == HeapType::MINIMUM)
		{
			if constexpr (HEAP_TYPE == HeapType::BIDIRECTIONAL) {
				while (index >= 3) {
					const INDEX grandparent = parent_of(parent_of(index));
					if (Base::get(index) >= Base::get(grandparent))
						break;

					Algorithms::swap(Base::get(index), Base::get(grandparent));
					index = grandparent;
				}
			}
			else {
				while (index != 0) {
					const INDEX parentIndex = parent_of(index);
					if (Base::get(parentIndex) <= Base::get(index))
						return;

					Algorithms::swap(Base::get(index), Base::get(parentIndex));
					index = parentIndex;
				}
			}
		}

		constexpr void trickle_down(const INDEX index)
			noexcept (is_nothrow_heap_operation)
		{
			if constexpr (HEAP_TYPE == HeapType::BIDIRECTIONAL) {
				if (is_min_level(index))
					trickle_down_min(index);
				else
					trickle_down_max(index);
			}
			else if constexpr (HEAP_TYPE == HeapType::MAXIMUM)
				trickle_down_max(index);
			else
				trickle_down_min(index);
		}

		constexpr void trickle_down_max(INDEX index)
			noexcept (is_nothrow_heap_operation)
			requires (HEAP_TYPE == HeapType::BIDIRECTIONAL || HEAP_TYPE == HeapType::MAXIMUM)
		{
			const INDEX size = Base::get_size();
			if constexpr (HEAP_TYPE == HeapType::BIDIRECTIONAL) {
				while (true) {
					const INDEX extreme = extreme_descendant<true>(index);
					if (extreme == index)
						return;

					const INDEX parentIndex = parent_of(extreme);
					if (parentIndex == index) {
						if (Base::get(extreme) > Base::get(index))
							Algorithms::swap(Base::get(extreme), Base::get(index));

						return;
					}
					if (Base::get(extreme) > Base::get(index)) {
						Algorithms::swap(Base::get(extreme), Base::get(index));
						if (Base::get(extreme) < Base::get(parentIndex))
							Algorithms::swap(Base::get(extreme), Base::get(parentIndex));

						index = extreme;
					}
				}
			}
			else {
				while (true) {
					INDEX extreme = index;

					const INDEX leftIndex = left_of(index);
					const INDEX rightIndex = right_of(index);
					if (leftIndex < size && Base::get(leftIndex) > Base::get(extreme))
						extreme = leftIndex;
					if (rightIndex < size && Base::get(rightIndex) > Base::get(extreme))
						extreme = rightIndex;
					if (extreme == index)
						return;

					Algorithms::swap(Base::get(index), Base::get(extreme));
					index = extreme;
				}
			}
		}

		constexpr void trickle_down_min(INDEX index)
			noexcept (is_nothrow_heap_operation)
			requires (HEAP_TYPE == HeapType::BIDIRECTIONAL || HEAP_TYPE == HeapType::MINIMUM)
		{
			const INDEX size = Base::get_size();
			if constexpr (HEAP_TYPE == HeapType::BIDIRECTIONAL) {
				while (true) {
					const INDEX extreme = extreme_descendant<false>(index);
					if (extreme == index)
						return;

					const INDEX parentIndex = parent_of(extreme);
					if (parentIndex == index) {
						if (Base::get(extreme) < Base::get(index))
							Algorithms::swap(Base::get(extreme), Base::get(index));

						return;
					}
					if (Base::get(extreme) < Base::get(index)) {
						Algorithms::swap(Base::get(extreme), Base::get(index));
						if (Base::get(extreme) > Base::get(parentIndex))
							Algorithms::swap(Base::get(extreme), Base::get(parentIndex));

						index = extreme;
					}
				}
			}
			else {
				while (true) {
					INDEX extreme = index;

					const INDEX leftIndex = left_of(index);
					const INDEX rightIndex = right_of(index);
					if (leftIndex < size && Base::get(leftIndex) < Base::get(extreme))
						extreme = leftIndex;
					if (rightIndex < size && Base::get(rightIndex) < Base::get(extreme))
						extreme = rightIndex;
					if (extreme == index)
						return;

					Algorithms::swap(Base::get(index), Base::get(extreme));
					index = extreme;
				}
			}
		}

#pragma endregion

#pragma region Extract & Insert

		[[nodiscard]] constexpr bool can_extract() const noexcept {
			return !Base::is_empty();
		}

		/// @brief Removes and returns the root value, restoring heap ordering.
		constexpr T extract()
			noexcept (std::is_nothrow_move_constructible_v<T> && is_nothrow_heap_operation)
		{
			require(can_extract());
			T root = std::move(Base::get(0));

			const INDEX lastIndex = Base::get_size() - 1;
			if (lastIndex != 0)
				reconstruct_at(Base::get_data(), Base::get(lastIndex));

			destroy_at(Base::get_data());

			--Base::size;
			if (Base::get_size() != 0)
				trickle_down(0);

			return root;
		}

		[[nodiscard]] constexpr bool can_insert(const INDEX count = 1) const noexcept {
			return Base::can_add(count);
		}

		constexpr void insert(const T& data)
			noexcept (std::is_nothrow_copy_constructible_v<T> && is_nothrow_heap_operation)
		{
			add(data);
		}

		constexpr void insert(T&& data)
			noexcept (std::is_nothrow_move_constructible_v<T> && is_nothrow_heap_operation)
		{
			add(std::move(data));
		}

#pragma endregion

#pragma region Operators

		friend std::ostream& operator<<(std::ostream& ostream, const Heap& heap) {
			INDEX power = 0;
			INDEX data = 1;
			for (INDEX index = 0; index < heap.get_size(); ++index) {
				if (index == data) {
					ostream << '\n';
					data += (1 << ++power);
				}
				ostream << heap.get(index) << "  ";
			}

			ostream << '\n';

			return ostream;
		}

#pragma endregion

#pragma region Iteration

		using Iterator = T*;
		using ConstIterator = const T*;

		[[nodiscard]] constexpr Iterator begin() noexcept {
			return Base::get_data();
		}

		[[nodiscard]] constexpr ConstIterator begin() const noexcept {
			return Base::get_data();
		}

		[[nodiscard]] constexpr ConstIterator cbegin() const noexcept {
			return Base::get_data();
		}

		[[nodiscard]] constexpr Iterator end() noexcept {
			return begin() + Base::get_size();
		}

		[[nodiscard]] constexpr ConstIterator end() const noexcept {
			return begin() + Base::get_size();
		}

		[[nodiscard]] constexpr ConstIterator cend() const noexcept {
			return cbegin() + Base::get_size();
		}

#pragma endregion

#pragma region Traversal

		// TODO: perhaps iterative variants of ordering

		template <std::invocable<INDEX> OPERATION>
		constexpr void in_order(OPERATION& operation, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<OPERATION&, INDEX>)
		{
			if (index == invalid_index)
				return;

			in_order(operation, left_of(index));
			std::invoke(operation, index);
			in_order(operation, right_of(index));
		}

		template <std::predicate<INDEX> PREDICATE>
		constexpr bool in_order(PREDICATE& predicate, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<PREDICATE&, INDEX>)
		{
			if (index == invalid_index)
				return true;

			if (!in_order(predicate, left_of(index)))
				return false;

			if (!std::invoke(predicate, index))
				return false;

			return in_order(predicate, right_of(index));
		}

		template <std::invocable<INDEX> OPERATION>
		constexpr void level_order(OPERATION operation)
			noexcept (std::is_nothrow_invocable_v<OPERATION&, INDEX>)
		{
			const INDEX size = Base::get_size();
			for (INDEX index = 0; index < size; ++index)
				operation(Base::get(index));
		}

		template <std::predicate<INDEX> PREDICATE>
		constexpr void level_order(PREDICATE predicate)
			noexcept (std::is_nothrow_invocable_v<PREDICATE&, INDEX>)
		{
			const INDEX size = Base::get_size();
			for (INDEX index = 0; index < size; ++index)
				if (!predicate(index))
					return;
		}

		template <std::invocable<INDEX> OPERATION>
		constexpr void post_order(OPERATION operation, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<OPERATION&, INDEX>)
		{
			if (index >= Base::get_size())
				return;

			operation(Base::get(index));
			pre_order(left_of(index));
			pre_order(right_of(index));
		}

		template <std::predicate<INDEX> PREDICATE>
		constexpr bool post_order(PREDICATE& predicate, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<PREDICATE&, INDEX>)
		{
			if (index == invalid_index)
				return true;

			if (!post_order(predicate, left_of(index)))
				return false;

			if (!post_order(predicate, right_of(index)))
				return false;

			return std::invoke(predicate, index);
		}

		template <std::invocable<INDEX> OPERATION>
		constexpr void pre_order(OPERATION operation, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<OPERATION&, INDEX>)
		{
			if (index >= Base::get_size())
				return;

			operation(Base::get(index));
			pre_order(left_of(index));
			pre_order(right_of(index));
		}

		template <std::predicate<INDEX> PREDICATE>
		constexpr bool pre_order(PREDICATE& predicate, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<PREDICATE&, INDEX>)
		{
			if (index == invalid_index)
				return true;

			if (!std::invoke(predicate, index))
				return false;

			if (!pre_order(predicate, left_of(index)))
				return false;

			return pre_order(predicate, right_of(index));
		}

#pragma endregion

#pragma region Testing

		[[nodiscard]] static bool run_tests()
			requires (Base::is_dynamic && is_nothrow_heap_operation
				&& requires { T{ 1 }; { T{ 1 } == T{ 1 } } -> std::convertible_to<bool>; })
		{
			Heap heap(8);
			heap.add(T{ 3 });
			heap.insert(T{ 7 });
			heap.emplace(5);
			const T expectedRoot = HEAP_TYPE == HeapType::MAXIMUM ? T{ 7 } : T{ 3 };
			if (heap.get_size() != 3 || heap.get(0) != expectedRoot || !heap.can_extract())
				return false;

			if (heap.extract() != expectedRoot || heap.get_size() != 2)
				return false;
			heap.remove(1);
			heap.insert(T{ 2 });
			if (heap.get_size() != 2 || heap.begin() == heap.end())
				return false;

			[[maybe_unused]] T first = heap.extract();
			[[maybe_unused]] T second = heap.extract();
			if (!heap.is_empty() || heap.can_extract())
				return false;

			if constexpr (Base::is_dynamic) {
				heap.reserve(16);
				heap.resize(12);
				heap.shrink(8);
				if (heap.get_capacity() != 8)
					return false;
			}
			return true;
		}

#pragma endregion

#pragma endregion

	};

}