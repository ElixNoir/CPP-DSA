#pragma once

#include "../Lists/Bitset.hpp"
#include "../Lists/Stack.hpp"
#include "../../Algorithms/Sorting/heap_sort.hpp"
#include "../../Algorithms/Math/Math.hpp"

namespace DSA {

	/**
	 * @brief Reuses element slots by storing freed indices in a stack.
	 *
	 * @tparam CONTAINER_POLICY Storage policy for the pooled elements and free-index stack.
	 * @tparam T_ Element type; its destructor must not throw.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class Pool : public Collection<CONTAINER_POLICY, T_> {
	public:

		using Base = Collection<CONTAINER_POLICY, T_>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;

		using BitsetPolicy = std::conditional_t<
			concepts::DynamicStoragePolicy<CONTAINER_POLICY>,
			HeapStoragePolicy<INDEX, CONTAINER_POLICY::template ALLOCATOR_TEMPLATE>,
			InlineStoragePolicy<((CONTAINER_POLICY::maximum_capacity + Bitmask<>::bit_count - 1) >> Bitmask<>::bit_shift)>
		>;

		constexpr static bool is_dynamic = Base::is_dynamic;

	protected:

		INDEX allocated_top = 0;
		Stack<CONTAINER_POLICY, INDEX> free_stack;

#pragma region Methods

		template <ResizeOperation RESIZE_OPERATION>
			requires (RESIZE_OPERATION != ResizeOperation::UNKNOWN) // TODO:FIX
		constexpr void helper_resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>
				&& (std::is_nothrow_move_constructible_v<T> || std::is_nothrow_copy_constructible_v<T>))
			requires is_dynamic
		{
			free_stack.grow(newCapacity);

			const INDEX capacity = Base::get_capacity();
			const INDEX bitsetCapacity = (capacity + Bitmask<>::bit_count - 1) >> Bitmask<>::bit_shift;
			const INDEX size = Base::get_size();

			Bitset<BitsetPolicy> bitset(bitsetCapacity);
			bitset.zero();
			for (INDEX index : free_stack)
				bitset.set_bit_at(index);

			T* const oldData = Base::get_data();
			T* const newData = ALLOCATOR::allocate(newCapacity);
			const INDEX targetSize = Base::get_target_size();

			INDEX count = targetSize;
			if constexpr (std::is_nothrow_move_constructible_v<T>) {
				for (INDEX index : bitset.zeros()) {
					if (count == 0)
						break;
					reconstruct_at(newData + index, std::move(oldData[index]));
					--count;
				}
			}
			else {
				try {
					for (INDEX index : bitset.zeros()) {
						if (count == 0)
							break;
						move_construct_at(newData + index, std::move(oldData[index]));
						--count;
					}
				}
				catch (...) {
					if constexpr (!std::is_trivially_destructible_v<T>) {
						for (INDEX index : bitset.zeros()) {
							if (count == size)
								break;
							destroy_at(newData + index);
							++count;
						}
					}

					ALLOCATOR::deallocate(newData);
					throw;
				}

				if constexpr (!std::is_trivially_destructible_v<T>) {
					for (INDEX index : bitset.zeros()) {
						if (count == size)
							break;
						destroy_at(oldData + index);
						++count;
					}
				}
			}

			ALLOCATOR::deallocate(oldData);

			Base::set_capacity(newCapacity);
			Base::set_data(newData);
			if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK)
				Base::set_size(targetSize);
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		Pool() noexcept = default;

		/// @brief Creates a pool with the specified initial element capacity.
		constexpr explicit Pool(const INDEX initialCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>
				&& noexcept(Stack<CONTAINER_POLICY, INDEX>(initialCapacity)))
		: Base(initialCapacity), free_stack(initialCapacity) {}

		constexpr ~Pool() noexcept
			requires concepts::Container<Base>
		{
			destroy();
		}

		/// @brief Destroys all currently allocated elements without changing the pool's bookkeeping.
		constexpr void destroy() noexcept { // TODO:FIX
			if constexpr (!std::is_trivially_destructible_v<T>) {
				const INDEX capacity = Base::get_capacity();
				const INDEX bitsetCapacity = (capacity + Bitmask<>::bit_count - 1) >> Bitmask<>::bit_shift;

				Bitset<BitsetPolicy> bitset;
				if constexpr (is_dynamic) {
					if constexpr (concepts::NothrowResizableStorage<Base>)
						bitset = Bitset<BitsetPolicy>(bitsetCapacity);
					else {
						try {
							bitset = Bitset<BitsetPolicy>(bitsetCapacity);
						}
						catch (...) { // destroy as efficiently as possible without needing to heap-allocate memory
							const INDEX freeStackSize = free_stack.get_size();
							Sorting::heap_sort(free_stack.get_data(), 0, freeStackSize);

							INDEX top = 0;
							INDEX startIndex = 0;
							while (top < freeStackSize) {
								const INDEX excludedIndex = free_stack.get(top);
								for (INDEX index = startIndex; index < excludedIndex; ++index)
									destroy_at(Base::get_data() + index);
								startIndex = excludedIndex + 1;
								++top;
							}

							destroy_range(Base::get_data() + freeStackSize, Base::get_data() + allocated_top);

							return;
						}
					}
				}
				bitset.zero();

				for (INDEX index : free_stack)
					bitset.set_bit_at(index);

				INDEX count = Base::get_size();
				for (INDEX index : bitset.zeros(bitsetCapacity)) {
					if (count == 0)
						break;
					destroy_at(Base::get_data() + index);
					--count;
				}
			}
		}

#pragma endregion

#pragma region Methods

#pragma region Add & Remove

		/// @brief Reserves a slot and returns its index.
		[[nodiscard]] constexpr INDEX add() noexcept {
			require(Base::can_add());
			INDEX index = free_stack.is_empty() ? allocated_top++ : free_stack.pop();
			++Base::size;
			return index;
		}

		/// @brief Constructs a copy of @p data in a free slot and returns its index.
		constexpr INDEX add(const T& data) 
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			require(Base::can_add());
			INDEX index;
			if (!free_stack.is_empty()) {
				index = free_stack.pop();
				if constexpr (std::is_nothrow_copy_constructible_v<T>)
					copy_construct_at(Base::get_data() + index, data);
				else {
					try {
						copy_construct_at(Base::get_data() + index, data);
					}
					catch (...) {
						free_stack.push(index);
						throw;
					}
				}
			}
			else {
				index = allocated_top;
				copy_construct_at(Base::get_data() + index, data);
				++allocated_top;
			}

			++Base::size;

			return index;
		}

		/// @brief Constructs a moved value in a free slot and returns its index.
		constexpr INDEX add(T&& data) 
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(Base::can_add());
			INDEX index;
			if (!free_stack.is_empty()) {
				index = free_stack.pop();
				if constexpr (std::is_nothrow_move_constructible_v<T>)
					move_construct_at(Base::get_data() + index, std::move(data));
				else {
					try {
						move_construct_at(Base::get_data() + index, std::move(data));
					}
					catch (...) {
						free_stack.push(index);
						throw;
					}
				}
			}
			else {
				index = allocated_top;
				move_construct_at(Base::get_data() + index, std::move(data));
				++allocated_top;
			}

			++Base::size;

			return index;
		}

		/// @brief Destroys the element at @p index and makes the slot reusable.
		constexpr void remove(const INDEX index) noexcept {
			require(Base::can_remove());
			require(index < allocated_top);
			destroy_at(Base::get_data() + index);
			free_stack.push(index);
			--Base::size;
		}

#pragma endregion

#pragma region Allocate & Deallocate

		/// @brief Reserves a slot and returns its index.
		constexpr INDEX allocate() noexcept {
			return add();
		}

		/// @brief Allocates a slot and copy-constructs its value.
		constexpr INDEX allocate(const T& data) 
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			return add(data);
		}

		/// @brief Allocates a slot and move-constructs its value.
		constexpr INDEX allocate(T&& data) 
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			return add(std::move(data));
		}

		/// @brief Releases the slot at @p index.
		constexpr void deallocate(const INDEX index) noexcept {
			remove(index);
		}

#pragma endregion

#pragma region Memory Management

		constexpr void double_capacity()
			noexcept (noexcept(grow(Base::get_capacity() << 1)))
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Base::get_capacity() << 1);
		}

		constexpr void expand(const float ratio = 1.5)
			noexcept (noexcept(grow(Math::ceiling(Base::get_capacity() * ratio))))
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Math::ceiling(Base::get_capacity() * ratio));
		}

		constexpr void empty()
			noexcept (concepts::NothrowResizableStorage<Base>)
		{
			destroy();
			free_stack.empty();
			allocated_top = 0;
			Base::set_size(0);
		}

		constexpr void grow(const INDEX newCapacity)
			noexcept (noexcept(helper_resize<ResizeOperation::GROW>(newCapacity)))
			requires is_dynamic
		{
			helper_resize<ResizeOperation::GROW>(newCapacity);
		}

		constexpr void reserve(const INDEX newCapacity)
			noexcept (noexcept(grow(newCapacity)))
			requires is_dynamic
		{
			if (newCapacity > Base::get_capacity())
				grow(newCapacity);
		}

#pragma endregion

		[[nodiscard]] static bool run_tests()
			requires (is_dynamic
				&& requires { T{ 1 }; { T{ 1 } == T{ 1 } } -> std::convertible_to<bool>; })
		{
			Pool pool(8);
			const INDEX first = pool.add(T{ 1 });
			const INDEX second = pool.allocate(T{ 2 });
			if (pool.get_size() != 2 || pool.get(first) != T{ 1 } || pool.get(second) != T{ 2 })
				return false;

			pool.remove(first);
			const INDEX reused = pool.add(T{ 3 });
			if (reused != first || pool.get(reused) != T{ 3 })
				return false;
			pool.deallocate(second);
			pool.remove(reused);
			if (!pool.is_empty())
				return false;

			const INDEX rawSlot = pool.allocate();
			construct_at(pool.get_data() + rawSlot, T{ 4 });
			pool.deallocate(rawSlot);
			pool.empty();
			if (!pool.is_empty())
				return false;

			pool.reserve(16);
			const INDEX finalIndex = pool.allocate(T{ 5 });
			const bool finalValueMatches = pool.get(finalIndex) == T{ 5 };
			pool.empty();
			return finalValueMatches && pool.get_capacity() == 16 && pool.is_empty();
		}

#pragma endregion

	};

}
