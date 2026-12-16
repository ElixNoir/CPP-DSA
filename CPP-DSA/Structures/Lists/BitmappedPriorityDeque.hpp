#pragma once

#include "../Arenas/TrackedContainer.hpp"
#include "Deque.hpp"

#include <utility>

namespace DSA {

	/**
	 * @brief A priority queue backed by one deque per priority and a bitset of active priorities.
	 *
	 * @tparam CONTAINER_POLICY Storage policy for the priority deques.
	 * @tparam DEQUE_CONTAINER_POLICY Storage policy for each priority's deque.
	 * @tparam T_ Value type stored in the priority deques; its destructor must not throw.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, typename DEQUE_CONTAINER_POLICY, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class BitmappedPriorityDeque : public TrackedContainer<CONTAINER_POLICY, Deque<DEQUE_CONTAINER_POLICY, T_>> {
	public:

#pragma region Definitions

		using Base = TrackedContainer<CONTAINER_POLICY, Deque<DEQUE_CONTAINER_POLICY, T_>>;
		using typename Base::INDEX;
		using typename Base::T;
		using Value = T_;

#pragma endregion

#pragma region Constructors & Destructors

		constexpr explicit BitmappedPriorityDeque(const INDEX initialCapacity)
		: Base(initialCapacity) {
			// TODO: verify whether this can be simplified
			INDEX constructed = 0;
			try {
				for (; constructed < Base::get_capacity();) {
					construct_at(Base::get_data() + constructed);
					++constructed;
					if constexpr (DEQUE_CONTAINER_POLICY::is_dynamic)
						Base::get(constructed - 1).grow(initialCapacity);
				}
			}
			catch (...) {
				while (constructed != 0)
					destroy_at(Base::get_data() + --constructed);
				throw;
			}
		}

		constexpr ~BitmappedPriorityDeque() noexcept {
			T* const data = Base::get_data();
			destroy_range(data, data + Base::get_capacity());
			Base::tracked.zero();
			Base::set_size(0);
		}

#pragma endregion

#pragma region Methods

#pragma region Dequeue & Enqueue

		[[nodiscard]] constexpr bool can_dequeue(const INDEX count = 1) const noexcept {
			return Base::can_remove(count);
		}

		[[nodiscard]] constexpr bool can_dequeue_from_priority(const INDEX priority, const INDEX count = 1) const noexcept {
			return priority < Base::get_capacity() && Base::get(priority).can_dequeue(count);
		}

		/// @brief Removes and returns the front value at the greatest nonempty priority.
		[[nodiscard]] constexpr Value dequeue_greatest()
			noexcept (std::is_nothrow_move_constructible_v<Value>)
		{
			require(can_dequeue());
			const INDEX priority = Base::find_last_tracked();
			auto& deque = Base::get(priority);
			Value data = deque.dequeue_front();
			if (deque.is_empty())
				Base::tracked.reset_bit_at(priority);
			--Base::size;
			return data;
		}

		/// @brief Removes and returns the front value at the least nonempty priority.
		[[nodiscard]] constexpr Value dequeue_least()
			noexcept (std::is_nothrow_move_constructible_v<Value>)
		{
			require(can_dequeue());
			const INDEX priority = Base::find_first_tracked();
			auto& deque = Base::get(priority);
			Value data = deque.dequeue_front();
			if (deque.is_empty())
				Base::untrack(priority);
			--Base::size;
			return data;
		}

		/// @brief Removes and returns one value from @p priority.
		[[nodiscard]] constexpr Value dequeue(const INDEX priority)
			noexcept (std::is_nothrow_move_constructible_v<Value>)
		{
			require(can_dequeue_from_priority(priority));
			auto& deque = Base::get(priority);
			Value data = deque.dequeue_front();
			if (deque.is_empty())
				Base::untrack(priority);
			--Base::size;
			return data;
		}

		[[nodiscard]] constexpr bool can_enqueue(const INDEX priority, const INDEX count = 1) const noexcept {
			const INDEX capacity = Base::get_capacity();
			return priority < capacity && Base::get(priority).can_enqueue(count);
		}

		/// @brief Enqueues a copy of @p data at @p priority.
		constexpr void enqueue(const INDEX priority, const Value& data)
			noexcept (std::is_nothrow_copy_constructible_v<Value>)
		{
			require(can_enqueue(priority));
			Base::get(priority).enqueue_back(data);
			Base::track(priority);
			++Base::size;
		}

		/// @brief Enqueues @p data at @p priority by move.
		constexpr void enqueue(const INDEX priority, Value&& data)
			noexcept (std::is_nothrow_move_constructible_v<Value>)
		{
			require(can_enqueue(priority));
			Base::get(priority).enqueue_back(std::move(data));
			Base::track(priority);
			++Base::size;
		}

#pragma endregion

		// TODO: memory management?

#pragma region Testing

		[[nodiscard]] static bool run_tests()
			requires (!is_dynamic && !DEQUE_CONTAINER_POLICY::is_dynamic
				&& std::is_nothrow_destructible_v<Value>
				&& requires { Value{ 1 }; { Value{ 1 } == Value{ 1 } } -> std::convertible_to<bool>; })
		{
			BitmappedPriorityDeque queue(4);
			queue.enqueue(1, Value{ 10 });
			queue.enqueue(3, Value{ 30 });
			queue.enqueue(1, Value{ 11 });
			queue.enqueue(2, Value{ 20 });
			if (queue.get_size() != 4 || !queue.can_dequeue()
				|| !queue.can_dequeue_from_priority(1, 2) || !queue.can_enqueue(0))
				return false;

			if (queue.dequeue_greatest() != Value{ 30 } || queue.dequeue_least() != Value{ 10 }
				|| queue.dequeue(1) != Value{ 11 } || queue.dequeue_greatest() != Value{ 20 })
				return false;
			return queue.get_size() == 0 && !queue.can_dequeue()
				&& !queue.can_dequeue_from_priority(1);
		}

#pragma endregion

#pragma endregion

	};

}
