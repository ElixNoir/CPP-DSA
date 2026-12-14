#pragma once

#include "../Lists/Bitset.hpp"
#include "../General/Collection.hpp"

namespace DSA {

	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class TrackedContainer : public Collection<CONTAINER_POLICY, T_> {
	public:

#pragma region Definitions

		using Base = Collection<CONTAINER_POLICY, T_>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;

		constexpr static auto bit_count = Bitmask<>::bit_count;
		constexpr static auto bit_shift = Bitmask<>::bit_shift;
		
		constexpr static bool is_dynamic = Base::is_dynamic;

		using Tracked = Bitset<ContainerPolicy<
			std::conditional_t<
				CONTAINER_POLICY::is_dynamic,
				HeapStoragePolicy<INDEX, CONTAINER_POLICY::template ALLOCATOR_TEMPLATE>,
				InlineStoragePolicy<((Base::maximum_capacity + bit_count - 1) >> bit_shift), INDEX>
			>
		>>;

		Tracked tracked;

#pragma endregion

	protected:

#pragma region Methods

		template <ResizeOperation RESIZE_OPERATION>
			requires (RESIZE_OPERATION != ResizeOperation::UNKNOWN)
		constexpr void helper_resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			const INDEX size = Base::get_size();

			T* const oldData = Base::get_data();
			T* const newData = ALLOCATOR::allocate(newCapacity);

			INDEX count;
			if constexpr (RESIZE_OPERATION == ResizeOperation::GROW)
				count = size;
			else
				count = Aggregation::minimum(newCapacity, size);
			const INDEX newSize = count;

			if constexpr (std::is_nothrow_move_constructible_v<T>) {
				for (INDEX index : tracked.ones()) {
					if (count == 0)
						break;
					reconstruct_at(newData + index, std::move(oldData[index]));
					--count;
				}
			}
			else {
				try {
					for (INDEX index : tracked.ones()) {
						if (count == 0)
							break;
						move_construct_at(newData + index, std::move(oldData[index]));
						--count;
					}
				}
				catch (...) {
					if constexpr (!std::is_trivially_destructible_v<T>) {
						for (INDEX index : tracked.ones()) {
							if (count == newSize)
								break;
							destroy_at(newData + index);
							++count;
						}
					}
					ALLOCATOR::deallocate(newData);
					throw;
				}

				if constexpr (!std::is_trivially_destructible_v<T>) {
					for (INDEX index : tracked.ones()) {
						if (count == newSize)
							break;
						destroy_at(oldData + index);
						++count;
					}
				}
			}

			ALLOCATOR::deallocate(oldData);

			Base::set_capacity(newCapacity);
			Base::set_data(newData);

			if constexpr (RESIZE_OPERATION == ResizeOperation::GROW)
				tracked.grow(get_bitset_capacity(newCapacity));
			else {
				Base::set_size(newSize);
				tracked.shrink(get_bitset_capacity(newCapacity));
			}
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		constexpr TrackedContainer() noexcept : Base(), tracked() {}

		constexpr explicit TrackedContainer(const INDEX initialCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires (is_dynamic)
		: Base(initialCapacity), tracked((initialCapacity + Bitmask<>::bit_count - 1) >> Bitmask<>::bit_shift) {
			tracked.zero();
		}

		~TrackedContainer() noexcept = default;

		constexpr ~TrackedContainer() noexcept
			requires concepts::Container<Base>
		{
			destroy();
			Base::set_size(0);
		}

		constexpr void destroy() noexcept {
			if constexpr (!std::is_trivially_destructible_v<T>) {
				INDEX count = Base::get_size();
				for (INDEX index : tracked.ones()) {
					if (count == 0)
						break;
					destroy_at(Base::get_data() + index);
					--count;
				}
			}
		}

#pragma endregion

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr INDEX get_bitset_capacity() const noexcept {
			const INDEX capacity = Base::get_capacity();
			return (capacity + bit_count - 1) >> bit_shift;
		}

		[[nodiscard]] constexpr static INDEX get_bitset_capacity(const INDEX explicitCapacity) noexcept {
			return (explicitCapacity + bit_count - 1) >> bit_shift;
		}

#pragma endregion

#pragma region Tracking

		[[nodiscard]] constexpr INDEX find_first_tracked() const noexcept {
			return tracked.template find_first_bit<true>();
		}

		[[nodiscard]] constexpr INDEX find_first_tracked_after(const INDEX begin) const noexcept {
			return tracked.template find_first_bit_after<true>(begin);
		}

		[[nodiscard]] constexpr INDEX find_first_tracked_at_or_after(const INDEX begin) const noexcept {
			return tracked.template find_first_bit_at_or_after<true>(begin);
		}

		[[nodiscard]] constexpr INDEX find_first_untracked() const noexcept {
			return tracked.template find_first_bit<false>();
		}

		[[nodiscard]] constexpr INDEX find_first_untracked_after(const INDEX begin) const noexcept {
			return tracked.template find_first_bit_after<false>(begin);
		}

		[[nodiscard]] constexpr INDEX find_first_untracked_at_or_after(const INDEX begin) const noexcept {
			return tracked.template find_first_bit_at_or_after<false>(begin);
		}

		[[nodiscard]] constexpr INDEX find_last_tracked() const noexcept {
			return tracked.template find_last_bit<true>();
		}

		[[nodiscard]] constexpr INDEX find_last_tracked_before(const INDEX end) const noexcept {
			return tracked.template find_last_bit_before<true>(end);
		}

		[[nodiscard]] constexpr INDEX find_last_tracked_at_or_before(const INDEX end) const noexcept {
			return tracked.template find_last_bit_at_or_before<true>(end);
		}

		[[nodiscard]] constexpr INDEX find_last_untracked() const noexcept {
			return tracked.template find_last_bit<false>();
		}

		[[nodiscard]] constexpr INDEX find_last_untracked_before(const INDEX end) const noexcept {
			return tracked.template find_last_bit_before<false>(end);
		}

		[[nodiscard]] constexpr INDEX find_last_untracked_at_or_before(const INDEX end) const noexcept {
			return tracked.template find_last_bit_at_or_before<false>(end);
		}

		[[nodiscard]] constexpr bool is_tracking(const INDEX index) const noexcept {
			return tracked.get_bit_at(index);
		}

		constexpr void track(const INDEX index) noexcept {
			tracked.set_bit_at(index);
		}

		constexpr void untrack(const INDEX index) noexcept {
			tracked.reset_bit_at(index);
		}

#pragma endregion

#pragma region Memory Management

		constexpr void double_capacity()
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			grow(capacity << 1);
		}

		constexpr void empty() noexcept {
			destroy();
			tracked.zero();
			Base::set_size(0);
		}

		constexpr void expand(float ratio = 1.5)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			grow(Math::ceiling(capacity * ratio), capacity);
		}

		constexpr void grow(INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			helper_resize<ResizeOperation::GROW>(newCapacity);
		}

		constexpr void reserve(INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			if (newCapacity > capacity)
				grow(newCapacity);
		}

		constexpr void resize(INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			if (newCapacity >= capacity)
				grow(newCapacity);
			else
				shrink(newCapacity);
		}

		constexpr void shrink(INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			helper_resize<ResizeOperation::SHRINK>(newCapacity);
		}

#pragma endregion

#pragma endregion

	};

}
