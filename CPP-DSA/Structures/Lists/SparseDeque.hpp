#pragma once

#include "../Arenas/TrackedContainer.hpp"

#include <utility>

namespace DSA {

	/**
	 * @brief A deque that permits holes while preserving a circular front-to-back span.
	 *
	 * @tparam CONTAINER_POLICY Storage policy used for the elements.
	 * @tparam T_ Element type; its destructor must not throw.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class SparseDeque : public TrackedContainer<CONTAINER_POLICY, T_> {
	public:

#pragma region Definitions

		using Base = TrackedContainer<CONTAINER_POLICY, T_>;
		using typename Base::INDEX;
		using typename Base::T;

#pragma endregion

	protected:

#pragma region Properties

		INDEX back = 0;
		INDEX front = 0;
		INDEX span = 0;

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr INDEX distance(const INDEX from, const INDEX to) const noexcept {
			const INDEX capacity = Base::get_capacity();
			return from < to ? to - from : capacity - from + to;
		}

		[[nodiscard]] constexpr INDEX next_index(const INDEX index) const noexcept {
			const INDEX capacity = Base::get_capacity();
			return (static_cast<INDEX>(index) + 1 == capacity)
				? INDEX{ 0 }
				: static_cast<INDEX>(index + 1);
		}

		[[nodiscard]] constexpr INDEX previous_index(const INDEX index) const noexcept {
			const INDEX capacity = Base::get_capacity();
			return index == 0
				? static_cast<INDEX>(capacity - 1)
				: static_cast<INDEX>(index - 1);
		}

		constexpr void normalize_front() noexcept {
			if (Base::get_size() == 0) {
				span = 0;
				front = back;
				return;
			}

			if (Base::is_tracking(front))
				return;

			const INDEX capacity = Base::get_capacity();
			const INDEX next = Base::find_first_tracked_at_or_after(next_index(front));
			if (next == capacity) {
				span = 0;
				Base::set_size(0);
				front = back;
				return;
			}

			const INDEX skipped = distance(front, next);
			front = next;
			span -= skipped;
		}

		constexpr void normalize_back() noexcept {
			if (Base::get_size() == 0) {
				span = 0;
				front = back;
				return;
			}

			const INDEX capacity = Base::get_capacity();
			const INDEX last = previous_index(back);
			const INDEX previous = Base::find_last_tracked_at_or_before(last);
			if (previous == capacity) {
				span = 0;
				Base::set_size(0);
				front = back;
				return;
			}

			const INDEX skipped = distance(next_index(previous), back);
			back = next_index(previous);
			span -= skipped;
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		using Base::Base;

#pragma endregion

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr INDEX get_back() const noexcept {
			return back;
		}

		[[nodiscard]] constexpr INDEX get_front() const noexcept {
			return front;
		}

		[[nodiscard]] constexpr INDEX get_span() const noexcept {
			return span;
		}

#pragma endregion

#pragma region Checks

		[[nodiscard]] constexpr bool is_full() const noexcept {
			const INDEX capacity = Base::get_capacity();
			return span == capacity;
		}

#pragma endregion

#pragma region Add & Remove

		[[nodiscard]] constexpr INDEX add_back(const T& data)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			require(!is_full());
			const INDEX index = back;

			copy_construct_at(Base::get_data() + index, data);
			Base::track(index);

			++Base::size;
			++span;
			back = next_index(back);

			return index;
		}

		[[nodiscard]] constexpr INDEX add_back(T&& data)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(!is_full());
			const INDEX index = back;

			move_construct_at(Base::get_data() + index, std::move(data));
			Base::track(index);

			++Base::size;
			++span;
			back = next_index(back);

			return index;
		}

		[[nodiscard]] constexpr INDEX add_front(const T& data)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			require(!is_full());
			const INDEX newFront = previous_index(front);

			copy_construct_at(Base::get_data() + newFront, data);
			Base::track(newFront);

			front = newFront;
			++Base::size;
			++span;

			return newFront;
		}

		[[nodiscard]] constexpr INDEX add_front(T&& data)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(!is_full());
			const INDEX newFront = previous_index(front);

			move_construct_at(Base::get_data() + newFront, std::move(data));
			Base::track(newFront);

			front = newFront;
			++Base::size;
			++span;

			return newFront;
		}

		constexpr void remove(const INDEX index) noexcept {
			require(Base::can_remove());
			require(Base::is_tracking(index));
			destroy_at(Base::get_data() + index);
			Base::untrack(index);

			Base::set_size(Base::get_size() - 1);
			if (Base::get_size() == 0) {
				span = 0;
				front = back;
				return;
			}

			normalize_front();
			normalize_back();
		}

		constexpr void remove_front() noexcept {
			require(Base::can_remove());
			destroy_at(Base::get_data() + front);
			Base::untrack(front);

			--Base::size;
			--span;
			front = next_index(front);

			normalize_front();
		}

		constexpr void remove_back() noexcept {
			require(Base::can_remove());
			const INDEX index = previous_index(back);

			destroy_at(Base::get_data() + index);
			Base::untrack(index);

			--Base::size;
			--span;
			back = index;

			normalize_back();
		}

#pragma endregion

#pragma region Dequeue, Enqueue, & Peek

		[[nodiscard]] constexpr bool can_dequeue(const INDEX count = 1) const noexcept {
			return Base::can_remove(count);
		}

		[[nodiscard]] constexpr T dequeue_front()
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(can_dequeue());
			T data = std::move(Base::get(front));
			remove_front();
			return data;
		}

		[[nodiscard]] constexpr T dequeue_back()
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(can_dequeue());
			T data = std::move(Base::get(previous_index(back)));
			remove_back();
			return data;
		}

		[[nodiscard]] constexpr bool can_enqueue(const INDEX count = 1)
			noexcept (noexcept(Base::can_add(count)))
		{
			return Base::can_add(count);
		}

		[[nodiscard]] constexpr INDEX enqueue_back(const T& data)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			return add_back(data);
		}

		[[nodiscard]] constexpr INDEX enqueue_back(T&& data)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			return add_back(std::move(data));
		}

		[[nodiscard]] constexpr INDEX enqueue_front(const T& data)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			return add_front(data);
		}

		[[nodiscard]] constexpr INDEX enqueue_front(T&& data)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			return add_front(std::move(data));
		}

		[[nodiscard]] constexpr bool can_peek() const noexcept {
			return !Base::is_empty();
		}

		[[nodiscard]] constexpr T& peek_front() noexcept {
			require(can_peek());
			return Base::get(front);
		}

		[[nodiscard]] constexpr const T& peek_front() const noexcept {
			require(can_peek());
			return Base::get(front);
		}

		[[nodiscard]] constexpr T& peek_back() noexcept {
			require(can_peek());
			return Base::get(previous_index(back));
		}

		[[nodiscard]] constexpr const T& peek_back() const noexcept {
			require(can_peek());
			return Base::get(previous_index(back));
		}

#pragma endregion

#pragma region Memory Management

		constexpr void empty()
			noexcept (concepts::NothrowResizableStorage<Base>)
		{
			Base::empty();
			back = 0;
			front = 0;
			span = 0;
		}

#pragma endregion

		[[nodiscard]] static bool run_tests()
			requires (Base::is_dynamic
				&& requires { T{ 1 }; { T{ 1 } == T{ 1 } } -> std::convertible_to<bool>; })
		{
			SparseDeque deque(8);
			const INDEX first = deque.add_back(T{ 1 });
			const INDEX hole = deque.add_back(T{ 2 });
			[[maybe_unused]] const INDEX last = deque.add_back(T{ 3 });
			deque.remove(hole);
			if (deque.get_size() != 2 || deque.is_tracking(hole) || deque.peek_front() != T{ 1 })
				return false;

			const INDEX front = deque.enqueue_front(T{ 4 });
			if (front != 7 || deque.peek_front() != T{ 4 } || deque.peek_back() != T{ 3 })
				return false;
			if (deque.dequeue_front() != T{ 4 } || deque.dequeue_back() != T{ 3 })
				return false;
			if (deque.peek_front() != T{ 1 } || deque.get_size() != 1)
				return false;

			deque.remove(first);
			if (!deque.is_empty() || deque.can_dequeue())
				return false;

			[[maybe_unused]] const INDEX backIndex = deque.enqueue_back(T{ 5 });
			[[maybe_unused]] const INDEX frontIndex = deque.enqueue_front(T{ 6 });
			deque.empty();
			if (!deque.is_empty() || deque.get_span() != 0)
				return false;

			deque.reserve(16);
			deque.resize(12);
			deque.shrink(8);
			return deque.get_capacity() == 8;
		}

#pragma endregion

	};

}
