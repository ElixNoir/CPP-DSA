#pragma once

#include "Algorithms/Math/Aggregation.hpp"
#include "General/Collection.hpp"
#include "Algorithms/Math/Math.hpp"

#include <memory>
#include <type_traits>
#include <utility>

namespace DSA {

	/**
	 * @brief A double-ended queue backed by circular contiguous storage.
	 *
	 * @tparam CONTAINER_POLICY Storage policy used for deque elements.
	 * @tparam T_ Element type; its destructor must not throw.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class Deque : public Collection<CONTAINER_POLICY, T_> {
	public:

#pragma region Definitions

		using Base = Collection<CONTAINER_POLICY, T_>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;

		constexpr static bool is_dynamic = Base::is_dynamic;

#pragma endregion

	protected:

#pragma region Properties

		INDEX back = 0;
		INDEX front = 0;

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr INDEX advance_index(const INDEX index, const INDEX count, const INDEX capacity) const noexcept {
			const INDEX distance_to_end = capacity - index;
			return count < distance_to_end ? index + count : count - distance_to_end;
		}

		template <ResizeOperation RESIZE_OPERATION>
			requires (RESIZE_OPERATION != ResizeOperation::UNKNOWN)
		constexpr void helper_resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			const INDEX size = Base::get_size();

			/* //! incomplete
			if constexpr (std::is_trivially_move_constructible_v<T> && concepts::ReallocatableAllocator<ALLOCATOR>) {
				T* const oldData = Base::get_data();
				T* const newData = ALLOCATOR::reallocate(oldData, newCapacity);

				if constexpr (!ALWAYS_NORMALIZE) {
					if (newData == oldData) {
						// normalize end but not front
					}
				}

				// normalize fallback

				return;
			}
			*/

			T* const newData = ALLOCATOR::allocate(newCapacity);
			T* const oldData = Base::get_data();
			const INDEX targetSize = Base::template get_target_size<RESIZE_OPERATION>(newCapacity);

			const INDEX firstChunk = Aggregation::minimum(targetSize, capacity - front);
			if constexpr (std::is_nothrow_move_constructible_v<T>) {
				if (targetSize != 0) {
					reconstruct_range<Direction::Forward, true, true>(newData, newData + firstChunk, oldData + front);
					if (targetSize - firstChunk != 0)
						reconstruct_range<Direction::Forward, true, true>(newData + firstChunk, newData + targetSize, oldData);
				}

				if constexpr (!std::is_trivially_destructible_v<T>) {
					if (targetSize < size) {
						const INDEX removedCount = size - targetSize;
						const INDEX removedStart = advance_index(front, targetSize, capacity);
						const INDEX removedFirstChunk = Aggregation::minimum(removedCount, capacity - removedStart);
						destroy_range(oldData + removedStart, oldData + removedStart + removedFirstChunk);
						if (removedCount - removedFirstChunk != 0)
							destroy_range(oldData, oldData + removedCount - removedFirstChunk);
					}
				}
			}
			else {
				if (targetSize != 0) {
					try {
						move_construct_range<Direction::Forward, true, true>(newData, newData + firstChunk, oldData + front);
					}
					catch (...) {
						ALLOCATOR::deallocate(newData);
						throw;
					}

					if (targetSize - firstChunk != 0) {
						try {
							move_construct_range<Direction::Forward, true, true>(newData + firstChunk, newData + targetSize, oldData);
						}
						catch (...) {
							destroy_range(newData, newData + firstChunk);
							ALLOCATOR::deallocate(newData);
							throw;
						}
					}
				}

				if constexpr (!std::is_trivially_destructible_v<T>) {
					if (size != 0) {
						const INDEX oldFirstChunk = Aggregation::minimum(size, capacity - front);
						const INDEX oldSecondChunk = size - oldFirstChunk;

						if (oldSecondChunk != 0)
							destroy_range<Direction::Backward>(oldData, oldData + oldSecondChunk);

						destroy_range<Direction::Backward>(oldData + front, oldData + front + oldFirstChunk);
					}
				}
			}

			ALLOCATOR::deallocate(oldData);

			Base::set_capacity(newCapacity);
			Base::set_data(newData);
			if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK)
				Base::set_size(targetSize);
			back = targetSize;
			front = 0;
		}


#pragma endregion

	public:

#pragma region Constructors

		using Base::Base;

#pragma endregion

#pragma region Destructors

		~Deque() noexcept = default;

		constexpr ~Deque() noexcept
			requires concepts::HasCapacity<Base>
		{
			if (Base::get_size() > 0)
				empty();
		}

#pragma endregion

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr INDEX get_back() const noexcept {
			return back;
		}

		[[nodiscard]] constexpr INDEX get_front() const noexcept {
			return front;
		}

		[[nodiscard]] constexpr T& operator[](const INDEX index) noexcept {
			require(index < Base::get_size());
			return Base::get(advance_index(front, index, Base::get_capacity()));
		}

		[[nodiscard]] constexpr const T& operator[](const INDEX index) const noexcept {
			require(index < Base::get_size());
			return Base::get(advance_index(front, index, Base::get_capacity()));
		}

#pragma endregion

#pragma region Add & Remove

		constexpr void add_back(const T& data)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			require(Base::can_add());
			const INDEX capacity = Base::get_capacity();
			copy_construct_at(Base::get_data() + back, data);
			back = (back + 1 == capacity) ? 0 : back + 1;
			++Base::size;
		}

		constexpr void add_back(T&& data)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(Base::can_add());
			const INDEX capacity = Base::get_capacity();
			move_construct_at(Base::get_data() + back, std::move(data));
			back = (back + 1 == capacity) ? 0 : back + 1;
			++Base::size;
		}

		constexpr void add_front(const T& data)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			require(Base::can_add());
			const INDEX capacity = Base::get_capacity();
			const INDEX newFront = (front == 0) ? capacity - 1 : front - 1;
			copy_construct_at(Base::get_data() + newFront, data);
			front = newFront;
			++Base::size;
		}

		constexpr void add_front(T&& data)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(Base::can_add());
			const INDEX capacity = Base::get_capacity();
			const INDEX newFront = (front == 0) ? capacity - 1 : front - 1;
			move_construct_at(Base::get_data() + newFront, std::move(data));
			front = newFront;
			++Base::size;
		}

		constexpr void remove_back() noexcept {
			require(Base::can_remove());
			const INDEX capacity = Base::get_capacity();
			back = (back == 0) ? capacity - 1 : back - 1;
			destroy_at(Base::get_data() + back);
			--Base::size;
		}

		constexpr void remove_back_many(const INDEX count) noexcept {
			require(count > 0);
			require(Base::can_remove(count));

			const INDEX capacity = Base::get_capacity();
			const INDEX newBack = back >= count ? back - count : capacity - (count - back);

			T* const data = Base::get_data();
			if (newBack < back)
				destroy_range<Direction::Backward>(data + newBack, data + back);
			else {
				destroy_range<Direction::Backward>(data, data + back);
				destroy_range<Direction::Backward>(data + newBack, data + capacity);
			}

			back = newBack;
			Base::size -= count;
		}

		constexpr void remove_front() noexcept {
			require(Base::can_remove());
			const INDEX capacity = Base::get_capacity();
			destroy_at(Base::get_data() + front);
			front = (front + 1 == capacity) ? 0 : front + 1;
			--Base::size;
		}

		constexpr void remove_front_many(const INDEX count) noexcept {
			require(count > 0);
			require(Base::can_remove(count));

			const INDEX capacity = Base::get_capacity();
			const INDEX newFront = advance_index(front, count, capacity);

			T* const data = Base::get_data();
			if (newFront > front)
				destroy_range(data + front, data + newFront);
			else {
				destroy_range(data + front, data + capacity);
				destroy_range(data, data + newFront);
			}

			front = newFront;
			Base::size -= count;
		}

#pragma endregion

#pragma region Dequeue, Enqueue, & Peek

		[[nodiscard]] constexpr bool can_dequeue(const INDEX count = 1) const noexcept {
			return Base::can_remove(count);
		}

		[[nodiscard]] constexpr T dequeue_back()
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(can_dequeue());
			const INDEX capacity = Base::get_capacity();
			const INDEX newBack = (back == 0) ? capacity - 1 : back - 1;
			T* const address = Base::get_data() + newBack;
			T data = std::move(*address);
			destroy_at(address);
			back = newBack;
			Base::set_size(Base::get_size() - 1);
			return data;
		}

		constexpr void dequeue_back_many(T* const destination, const INDEX count)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(can_dequeue(count));
			if (count == 0)
				return;
			const INDEX capacity = Base::get_capacity();
			const INDEX newBack = back >= count ? back - count : capacity - (count - back);

			T* const data = Base::get_data();
			const INDEX distanceToEnd = static_cast<INDEX>(capacity - newBack);
			const INDEX firstChunk = count < distanceToEnd ? count : distanceToEnd;
			const INDEX secondChunk = count - firstChunk;
			move_construct_range(destination, destination + firstChunk, data + newBack);
			if constexpr (std::is_nothrow_move_constructible_v<T>) {
				if (secondChunk != 0)
					move_construct_range(destination + firstChunk, destination + count, data);
			} else {
				try {
					if (secondChunk != 0)
						move_construct_range(destination + firstChunk, destination + count, data);
				}
				catch (...) {
					destroy_range(destination, destination + firstChunk);
					throw;
				}
			}

			destroy_range(data + newBack, data + newBack + firstChunk);
			if (secondChunk != 0)
				destroy_range(data, data + secondChunk);
			back = newBack;
			Base::set_size(Base::get_size() - count);
		}

		[[nodiscard]] constexpr T dequeue_front()
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(can_dequeue());
			const INDEX capacity = Base::get_capacity();
			T* const address = Base::get_data() + front;
			T data = std::move(*address);
			destroy_at(address);
			front = (front + 1 == capacity) ? 0 : front + 1;
			Base::set_size(Base::get_size() - 1);
			return data;
		}

		constexpr void dequeue_front_many(T* const destination, const INDEX count)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(can_dequeue(count));
			if (count == 0)
				return;
			const INDEX capacity = Base::get_capacity();

			T* const data = Base::get_data();
			const INDEX distanceToEnd = static_cast<INDEX>(capacity - front);
			const INDEX firstChunk = count < distanceToEnd ? count : distanceToEnd;
			const INDEX secondChunk = count - firstChunk;
			move_construct_range(destination, destination + firstChunk, data + front);
			if constexpr (std::is_nothrow_move_constructible_v<T>) {
				if (secondChunk != 0)
					move_construct_range(destination + firstChunk, destination + count, data);
			} else {
				try {
					if (secondChunk != 0)
						move_construct_range(destination + firstChunk, destination + count, data);
				}
				catch (...) {
					destroy_range(destination, destination + firstChunk);
					throw;
				}
			}

			destroy_range(data + front, data + front + firstChunk);
			if (secondChunk != 0)
				destroy_range(data, data + secondChunk);
			front = advance_index(front, count, capacity);
			Base::set_size(Base::get_size() - count);
		}

		[[nodiscard]] constexpr bool can_enqueue(const INDEX count = 1) const noexcept {
			return Base::can_add(count);
		}

		constexpr void enqueue_back(const T& data)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			add_back(data);
		}

		constexpr void enqueue_back(T&& data)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			add_back(std::move(data));
		}

		constexpr void enqueue_front(const T& data)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			add_front(data);
		}

		constexpr void enqueue_front(T&& data)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			add_front(std::move(data));
		}

		[[nodiscard]] constexpr bool can_peek() const noexcept {
			return !Base::is_empty();
		}

		[[nodiscard]] constexpr T& peek_back() noexcept {
			require(can_peek());
			const INDEX capacity = Base::get_capacity();
			return Base::get((back == 0) ? capacity - 1 : back - 1);
		}

		[[nodiscard]] constexpr const T& peek_back() const noexcept {
			require(can_peek());
			const INDEX capacity = Base::get_capacity();
			return Base::get((back == 0) ? capacity - 1 : back - 1);
		}

		[[nodiscard]] constexpr T& peek_front() noexcept {
			require(can_peek());
			return Base::get(front);
		}

		[[nodiscard]] constexpr const T& peek_front() const noexcept {
			require(can_peek());
			return Base::get(front);
		}

#pragma endregion

#pragma region Memory Management

		constexpr void double_capacity()
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Base::get_capacity() << 1);
		}

		constexpr void empty() noexcept {
			if constexpr (!std::is_trivially_destructible_v<T>) {
				const INDEX capacity = Base::get_capacity();
				T* const data = Base::get_data();
				const INDEX end = advance_index(front, Base::get_size(), capacity);
				if (end > front)
					destroy_range(data + front, data + end);
				else {
					destroy_range(data + front, data + capacity);
					destroy_range(data, data + end);
				}
			}
			Base::set_size(0);
			front = 0;
			back = 0;
		}

		constexpr void expand(const float ratio = 1.5)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Math::ceiling(Base::get_capacity() * ratio));
		}

		constexpr void grow(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			helper_resize<ResizeOperation::GROW>(newCapacity);
		}

		constexpr void resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			if (newCapacity > capacity)
				grow(newCapacity);
			else if (newCapacity < capacity)
				shrink(newCapacity);
		}

		constexpr void reserve(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			if (newCapacity > Base::get_capacity())
				grow(newCapacity);
		}

		constexpr void shrink(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			helper_resize<ResizeOperation::SHRINK>(newCapacity);
		}

#pragma endregion

		[[nodiscard]] static bool run_tests()
			requires requires { T{ 1 }; { T{ 1 } == T{ 1 } } -> std::convertible_to<bool>; }
		{
			Deque deque;
			if constexpr (Base::is_dynamic)
				deque.grow(8);

			deque.add_back(T{ 1 });
			deque.add_front(T{ 2 });
			deque.enqueue_back(T{ 3 });
			if (deque.get_size() != 3 || deque.peek_front() != T{ 2 } || deque.peek_back() != T{ 3 })
				return false;

			if (deque.dequeue_front() != T{ 2 } || deque.dequeue_back() != T{ 3 })
				return false;
			deque.enqueue_front(T{ 4 });
			if (deque.peek_front() != T{ 4 } || deque.peek_back() != T{ 1 })
				return false;

			deque.remove_front();
			deque.add_back(T{ 5 });
			deque.add_back(T{ 6 });
			std::allocator<T> allocator;
			T* const destination = allocator.allocate(2);
			deque.dequeue_back_many(destination, 2);
			const bool dequeuedValuesMatch = destination[0] == T{ 5 } && destination[1] == T{ 6 };
			std::destroy_n(destination, 2);
			allocator.deallocate(destination, 2);
			if (!dequeuedValuesMatch || deque.get_size() != 1)
				return false;

			deque.enqueue_front(T{ 7 });
			deque.add_front(T{ 8 });
			T* const frontDestination = allocator.allocate(2);
			deque.dequeue_front_many(frontDestination, 2);
			const bool frontValuesMatch = frontDestination[0] == T{ 8 } && frontDestination[1] == T{ 7 };
			std::destroy_n(frontDestination, 2);
			allocator.deallocate(frontDestination, 2);
			if (!frontValuesMatch || deque.get_size() != 1)
				return false;

			deque.remove_front_many(1);
			deque.add_back(T{ 9 });
			deque.add_back(T{ 10 });
			deque.remove_back_many(2);
			if (!deque.is_empty())
				return false;

			deque.empty();
			if (!deque.is_empty() || deque.can_dequeue())
				return false;

			if constexpr (Base::is_dynamic) {
				deque.reserve(16);
				deque.resize(12);
				deque.shrink(8);
				if (deque.get_capacity() != 8)
					return false;
			}
			return true;
		}

#pragma endregion

	};

}
