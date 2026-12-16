#pragma once

#include "../../General/Collection.hpp"

#include <utility>

namespace DSA {

	namespace concepts {

		template <typename T>
		concept LinkedNode = requires(T t) {

			typename T::NODE_REFERENCE_TYPE;

			{ t.next } -> std::convertible_to<typename std::remove_const_t<T>::NODE_REFERENCE_TYPE>;

		};

		template <typename T>
		concept LinkedValueNode = LinkedNode<T> && requires(T t) {

			typename T::T;

			{ t.value } -> std::convertible_to<typename std::remove_const_t<T>::T>;

		};

	}

	template <std::unsigned_integral NODE_REFERENCE_TYPE_ = uint32_t>
	struct LinkedNode {

		using NODE_REFERENCE_TYPE = NODE_REFERENCE_TYPE_;

#pragma region Properties

		NODE_REFERENCE_TYPE next;

#pragma endregion

	};

	template <typename T_, std::unsigned_integral NODE_REFERENCE_TYPE = uint32_t>
	struct LinkedValueNode : LinkedNode<NODE_REFERENCE_TYPE> {

		using T = T_;

#pragma region Properties

		T value;

#pragma endregion

	};

	struct LinkedListDerivation : CollectionDerivation {

		constexpr static bool is_offset = true;
		constexpr static bool is_sparse = true;

	};

	/**
	 * @brief A singly linked list backed by reusable indices in a container policy.
	 *
	 * @tparam CONTAINER_POLICY Storage policy for list nodes.
	 * @tparam LINKED_NODE Node type; its destructor must not throw.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, concepts::LinkedNode LINKED_NODE = LinkedNode<typename CONTAINER_POLICY::INDEX>>
		requires std::is_nothrow_destructible_v<LINKED_NODE>
	class LinkedList : public Collection<CONTAINER_POLICY, LINKED_NODE, LinkedListDerivation> {
	public:

#pragma region Definitions

		using Base = Collection<CONTAINER_POLICY, LINKED_NODE, LinkedListDerivation>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;

		using Self = LinkedList;

		constexpr static bool is_dynamic = Base::is_dynamic;

		constexpr static INDEX invalid_index = Base::invalid_index;

#pragma endregion

	protected:

#pragma region Properties

		INDEX head = invalid_index;
		INDEX free_head = invalid_index;
		INDEX allocated_top = 0;

#pragma endregion

#pragma region Methods

#pragma region Allocate & Deallocate

		[[nodiscard]] constexpr bool can_allocate(const INDEX count = 1) const noexcept {
			return Base::can_add(count);
		}

		[[nodiscard]] constexpr INDEX allocate() noexcept {
			require(Base::can_add());
			INDEX index = free_head;
			if (index != invalid_index)
				free_head = next_of(index);
			else
				index = allocated_top++;

			++Base::size;

			return index;
		}

		template <typename... ARGUMENTS>
		[[nodiscard]] constexpr INDEX allocate(ARGUMENTS&&... arguments)
			noexcept (std::is_nothrow_constructible_v<typename T::T, ARGUMENTS&&...>)
			requires concepts::LinkedValueNode<T>
		{
			require(Base::can_add());
			INDEX index = free_head;
			if (index != invalid_index) {
				T& node = Base::get(index);
				construct_at(&node.value, std::forward<ARGUMENTS>(arguments)...);
				free_head = node.next;
				node.next = invalid_index;
			}
			else {
				T& node = Base::get(allocated_top);
				construct_at(&node.value, std::forward<ARGUMENTS>(arguments)...);
				index = allocated_top++;
				node.next = invalid_index;
			}

			++Base::size;

			return index;
		}

		[[nodiscard]] constexpr bool can_deallocate(const INDEX count = 1) const noexcept {
			return Base::can_remove(count);
		}

		constexpr void deallocate(const INDEX index) noexcept {
			require(Base::can_remove());
			require(index < allocated_top);
			// TODO: require iterator
			//for (INDEX freeIndex = free_head; freeIndex != invalid_index; freeIndex = next_of(freeIndex))
			//	require(freeIndex != index);
			T& node = Base::get(index);
			if constexpr (concepts::LinkedValueNode<T>)
				destroy_at(&node.value);
			node.next = free_head;
			free_head = index;
			--Base::size;
		}

#pragma endregion

#pragma region Resize

		template <ResizeOperation RESIZE_OPERATION, bool IS_DENSE = true>
			requires (RESIZE_OPERATION != ResizeOperation::UNKNOWN)
		constexpr void helper_resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			if constexpr (std::is_trivially_copyable_v<T> && IS_DENSE) {
				Base::template resize_from_size<RESIZE_OPERATION>(newCapacity, get_allocated_top());
				return;
			}

			T* const newData = ALLOCATOR::allocate(newCapacity);
			T* const oldData = Base::get_data();
			const INDEX targetSize = Base::get_target_size();

			if constexpr (std::is_nothrow_move_constructible_v<T>) {
				INDEX count = targetSize;
				if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK) {
					forward_order([count, newData](const INDEX index) -> bool {
						if (count == 0)
							return false;
						reconstruct_at(newData + index, Base::get(index));
						--count;
						return true;
					}, head);
				}
				else {
					forward_order([newData](const INDEX index) {
						reconstruct_at(newData + index, Base::get(index));
					}, head);
				}
			}
			else {
				INDEX count = targetSize;
				if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK) {
					try {
						forward_order([count, newData](const INDEX index) -> bool {
							if (count == 0)
								return false;
							move_construct_at(newData + index, Base::get(index));
							--count;
							return true;
						}, head);
					}
					catch (...) {
						forward_order([count, newData, targetSize](const INDEX index) -> bool {
							if (count == targetSize)
								return false;
							destroy_at(newData + index);
							++count;
							return true;
						}, head);

						ALLOCATOR::deallocate(newData);
						throw;
					}
				}
				else {
					try {
						forward_order([newData](const INDEX index) {
							move_construct_at(newData + index, Base::get(index));
						}, head);
					}
					catch (...) {
						forward_order([newData](const INDEX index) {
							destroy_at(newData + index);
						}, head);

						ALLOCATOR::deallocate(newData);
						throw;
					}
				}

				if constexpr (!std::is_trivially_destructible_v<T>) {
					forward_order([oldData](const INDEX index) {
						destroy_at(oldData + index);
					}, head);
				}
			}

			ALLOCATOR::deallocate(oldData);

			Base::set_capacity(newCapacity);
			Base::set_data(newData);
			if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK)
				Base::set_size(targetSize);
		}

#pragma endregion

#pragma endregion

	public:

#pragma region Constructors & Destructors

		using Base::Base;

		~LinkedList() noexcept = default;

		constexpr ~LinkedList() noexcept
			requires (!std::is_trivially_destructible_v<T>)
		{
			destroy();
		}

		constexpr void destroy() noexcept {
			if constexpr (!std::is_trivially_destructible_v<T>) {
				forward_order([this](const INDEX index) {
					destroy_at(Base::get_data() + index);
				}, head);
			}
		}

#pragma endregion

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr INDEX get_allocated_top() const noexcept {
			return allocated_top;
		}

		[[nodiscard]] constexpr INDEX get_free_head() const noexcept {
			return free_head;
		}

		[[nodiscard]] constexpr INDEX get_head() const noexcept {
			return head;
		}

		[[nodiscard]] constexpr INDEX next_of(INDEX index) const noexcept {
			return Base::get(index).next;
		}

		[[nodiscard]] constexpr auto value_of(INDEX index) const noexcept
			requires concepts::LinkedValueNode<T>
		{
			return Base::get(index).value;
		}

#pragma endregion

#pragma region Add & Remove

		[[nodiscard]] constexpr INDEX add(const T::T& value)
			noexcept (noexcept(allocate(value)))
			requires concepts::LinkedValueNode<T>
		{
			const INDEX index = allocate(value);
			/*
			if (head == invalid_index)
				tail = index;
			*/
			Base::get(index).next = head;
			head = index;

			return index;
		}

		[[nodiscard]] constexpr INDEX add(T::T&& value)
			noexcept (noexcept(allocate(std::move(value))))
			requires concepts::LinkedValueNode<T>
		{
			const INDEX index = allocate(std::move(value));
			/*
			if (head == invalid_index)
				tail = index;
			*/
			Base::get(index).next = head;
			head = index;

			return index;
		}

		[[nodiscard]] constexpr bool can_remove_head() noexcept {
			return Base::can_remove();
		}

		constexpr void remove_head() noexcept {
			require(can_remove_head());
			const INDEX nextHead = next_of(head);
			deallocate(head);
			head = nextHead;
		}

		[[nodiscard]] constexpr bool can_remove_next_of(const INDEX index) noexcept {
			return next_of(index) != invalid_index;
		}

		constexpr void remove_next_of(const INDEX index) noexcept {
			require(can_remove_next_of(index));
			const INDEX nextIndex = next_of(index);
			const INDEX nextNextIndex = next_of(nextIndex);
			deallocate(nextIndex);
			Base::get(index).next = nextNextIndex;
		}

#pragma endregion

#pragma region Append, Pop, & Prepend

		[[nodiscard]] constexpr INDEX append_to(const T::T& value, const INDEX index)
			noexcept (noexcept(allocate(value)))
			requires concepts::LinkedValueNode<T>
		{
			const INDEX newIndex = allocate(value);
			const INDEX nextIndex = next_of(index);
			Base::get(newIndex).next = nextIndex;
			Base::get(index).next = newIndex;
			return newIndex;
		}

		[[nodiscard]] constexpr INDEX append_to(T::T&& value, const INDEX index)
			noexcept (noexcept(allocate(std::move(value))))
			requires concepts::LinkedValueNode<T>
		{
			const INDEX newIndex = allocate(std::move(value));
			const INDEX nextIndex = next_of(index);
			Base::get(newIndex).next = nextIndex;
			Base::get(index).next = newIndex;
			return newIndex;
		}

		[[nodiscard]] constexpr INDEX prepend(const T::T& value)
			noexcept (noexcept(add(value)))
			requires concepts::LinkedValueNode<T>
		{
			return add(value);
		}

		[[nodiscard]] constexpr INDEX prepend(T::T&& value)
			noexcept (noexcept(add(std::move(value))))
			requires concepts::LinkedValueNode<T>
		{
			return add(std::move(value));
		}

		[[nodiscard]] constexpr bool can_pop() noexcept {
			return can_remove_head();
		}

		constexpr void pop() noexcept {
			require(can_pop());
			remove_head();
		}

		[[nodiscard]] constexpr auto pop()
			noexcept (std::is_nothrow_move_constructible_v<typename T::T>)
			requires concepts::LinkedValueNode<T>
		{
			auto value = std::move(Base::get(head).value);
			remove_head();
			return value;
		}

		[[nodiscard]] constexpr bool can_pop_next_of(INDEX index) noexcept {
			return can_remove_next_of(index);
		}

		constexpr void pop_next_of(INDEX index) noexcept {
			require(can_pop_next_of(index));
			remove_next_of(index);
		}

		[[nodiscard]] constexpr auto pop_next_of(INDEX index)
			noexcept (std::is_nothrow_move_constructible_v<typename T::T>)
			requires concepts::LinkedValueNode<T>
		{
			const INDEX nextIndex = next_of(index);
			auto value = std::move(Base::get(nextIndex).value);
			const INDEX nextNextIndex = next_of(nextIndex);
			deallocate(nextIndex);
			Base::get(index).next = nextNextIndex;
			return value;
		}

#pragma endregion

#pragma region Iteration

		template <concepts::LinkedNode T_>
		class Iterator {
		public:

			using INDEX = Base::INDEX;
			using T = T_;

#pragma region C++ Iterator Traits

			using iterator_category = std::forward_iterator_tag;
			using value_type = T;
			using difference_type = std::ptrdiff_t;
			using pointer = T*;
			using reference = T&;

#pragma endregion

		protected:

#pragma region Properties

			T* data;
			INDEX index;

#pragma endregion

		public:

#pragma region Constructors & Destructors

			constexpr Iterator(T* data, INDEX first)
				noexcept : data(data), index(first) {}

#pragma endregion

#pragma region Operators

			[[nodiscard]] constexpr T& operator*() const noexcept {
				return data[index];
			}

			constexpr Iterator& operator++() noexcept {
				index = data[index].next;
				return *this;
			}

			[[nodiscard]] constexpr bool operator!=(const Iterator& other) const noexcept {
				return index != other.index;
			}

#pragma endregion

		};

		constexpr Iterator<T> begin() noexcept {
			return Iterator<T>(Base::get_data() + head);
		}

		constexpr Iterator<const T> begin() const noexcept {
			return Iterator<const T>(Base::get_data() + head);
		}

		/*
		constexpr Iterator<T> end() noexcept {
			return Iterator<T>(Base::get_data() + tail);
		}

		constexpr Iterator<const T> end() const noexcept {
			return Iterator<const T>(Base::get_data() + tail);
		}
		*/

		constexpr Iterator<T> iterator_at(const INDEX index) noexcept {
			return Iterator<T>(Base::get_data() + index);
		}

		constexpr Iterator<const T> iterator_at(const INDEX index) const noexcept {
			return Iterator<const T>(Base::get_data() + index);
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
			destroy();
			Base::set_size(0);
			head = invalid_index;
			free_head = invalid_index;
			allocated_top = 0;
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

		constexpr void reserve(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			if (newCapacity > Base::get_capacity())
				grow(newCapacity);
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

		constexpr void shrink(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			helper_resize<ResizeOperation::SHRINK>(newCapacity);
		}

#pragma endregion

#pragma region Setters

		constexpr void set_allocated_top(const INDEX newAllocatedTop) noexcept {
			allocated_top = newAllocatedTop;
		}

		constexpr void set_free_head(const INDEX newFreeHead) noexcept {
			free_head = newFreeHead;
		}

		constexpr void set_head(const INDEX newHead) noexcept {
			head = newHead;
		}

#pragma endregion

#pragma region Seek

		[[nodiscard]] constexpr INDEX seek(const INDEX nth) const noexcept {
			return seek(nth, head);
		}

		[[nodiscard]] constexpr INDEX seek(const INDEX nth, INDEX begin) const noexcept {
			for (INDEX index = 0; index < nth && begin != invalid_index; ++index)
				begin = next_of(begin);

			return begin;
		}

		[[nodiscard]] constexpr INDEX seek_previous_of(const INDEX index) const noexcept {
			return seek_previous_of(index, head);
		}

		[[nodiscard]] constexpr INDEX seek_previous_of(const INDEX index, INDEX begin) const noexcept {
			while (begin != invalid_index) {
				const INDEX nextIndex = next_of(begin);
				if (nextIndex == index)
					return begin;

				begin = nextIndex;
			}

			return invalid_index;
		}

#pragma endregion

#pragma region Traverse

		template <std::invocable<INDEX> OPERATION>
		constexpr void forward_order(OPERATION operation, INDEX index)
			noexcept (std::is_nothrow_invocable_v<OPERATION&, INDEX>)
		{
			while (index != invalid_index) {
				const INDEX nextIndex = next_of(index);
				operation(index);
				index = nextIndex;
			}
		}

		template <std::predicate<INDEX> PREDICATE>
		constexpr void forward_order(PREDICATE predicate, INDEX index)
			noexcept (std::is_nothrow_invocable_v<PREDICATE&, INDEX>)
		{
			while (index != invalid_index) {
				const INDEX nextIndex = next_of(index);
				if (!predicate(index))
					return;
				index = nextIndex;
			}
		}

#pragma endregion

#pragma region Testing

		template <typename VALUE = typename T::T>
		[[nodiscard]] static bool run_tests()
		requires (is_dynamic && concepts::LinkedValueNode<T>
			&& requires { VALUE{ 1 }; { VALUE{ 1 } == VALUE{ 1 } } -> std::convertible_to<bool>; })
		{
			LinkedList list(8);
			const INDEX first = list.add(VALUE{ 1 });
			const INDEX last = list.append_to(VALUE{ 2 }, first);
			const INDEX head = list.prepend(VALUE{ 3 });
			if (list.get_size() != 3 || list.get_head() != head
				|| list.value_of(list.seek(0)) != VALUE{ 3 }
				|| list.value_of(list.seek(1)) != VALUE{ 1 }
				|| list.value_of(list.seek(2)) != VALUE{ 2 }
				|| list.seek_previous_of(last) != first)
				return false;

			if (list.pop_next_of(head) != VALUE{ 1 } || list.get_size() != 2)
				return false;
			if (list.pop() != VALUE{ 3 } || list.get_head() != last)
				return false;

			if (list.value_of(list.get_head()) != VALUE{ 2 })
				return false;
			list.remove_head();
			if (!list.is_empty())
				return false;

			if (const INDEX reused = list.add(VALUE{ 4 });
				list.value_of(reused) != VALUE{ 4 })
				return false;
			list.empty();
			return list.is_empty() && list.get_head() == invalid_index;
		}

#pragma endregion

#pragma endregion

	};

}
