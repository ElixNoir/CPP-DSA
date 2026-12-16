#pragma once

#include "../Lists/Bitset.hpp"
#include "../General/Collection.hpp"

namespace DSA {

	/**
	 * @brief A collection that tracks which storage slots currently contain live elements.
	 *
	 * @tparam CONTAINER_POLICY Element storage policy.
	 * @tparam T_ Element type; its destructor must not throw.
	 */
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

		using TrackedBitset = Bitset<ContainerPolicy<
			std::conditional_t<
				CONTAINER_POLICY::is_dynamic,
				HeapStoragePolicy<INDEX, CONTAINER_POLICY::template ALLOCATOR_TEMPLATE>,
				InlineStoragePolicy<((Base::maximum_capacity + bit_count - 1) >> bit_shift), INDEX>
			>
		>>;
		using Tracked = TrackedBitset;

#pragma endregion

	protected:

#pragma region Properties

		TrackedBitset tracked;

#pragma endregion

#pragma region Methods

		template <std::unsigned_integral BIT_INDEX>
		[[nodiscard]] constexpr INDEX clamp_tracked_index(const BIT_INDEX index) const noexcept {
			return index < Base::get_capacity() ? static_cast<INDEX>(index) : Base::invalid_index;
		}

		template <ResizeOperation RESIZE_OPERATION>
			requires (RESIZE_OPERATION == ResizeOperation::GROW || RESIZE_OPERATION == ResizeOperation::SHRINK)
		constexpr void helper_resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>
				&& (RESIZE_OPERATION == ResizeOperation::GROW
					? noexcept(tracked.grow(get_bitset_capacity(newCapacity)))
					: noexcept(tracked.shrink(get_bitset_capacity(newCapacity)))))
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

		constexpr TrackedContainer() noexcept : Base(), tracked() {
			if constexpr (!is_dynamic)
				tracked.zero();
		}

		constexpr explicit TrackedContainer(const INDEX initialCapacity)
			noexcept (noexcept(Base(initialCapacity))
				&& noexcept(TrackedBitset(get_bitset_capacity(initialCapacity))))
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
			return clamp_tracked_index(tracked.template find_first_bit<true>());
		}

		[[nodiscard]] constexpr INDEX find_first_tracked_after(const INDEX begin) const noexcept {
			return clamp_tracked_index(tracked.template find_first_bit_after<true>(begin));
		}

		[[nodiscard]] constexpr INDEX find_first_tracked_at_or_after(const INDEX begin) const noexcept {
			return clamp_tracked_index(tracked.template find_first_bit_at_or_after<true>(begin));
		}

		[[nodiscard]] constexpr INDEX find_first_untracked() const noexcept {
			return clamp_tracked_index(tracked.template find_first_bit<false>());
		}

		[[nodiscard]] constexpr INDEX find_first_untracked_after(const INDEX begin) const noexcept {
			return clamp_tracked_index(tracked.template find_first_bit_after<false>(begin));
		}

		[[nodiscard]] constexpr INDEX find_first_untracked_at_or_after(const INDEX begin) const noexcept {
			return clamp_tracked_index(tracked.template find_first_bit_at_or_after<false>(begin));
		}

		[[nodiscard]] constexpr INDEX find_last_tracked() const noexcept {
			return clamp_tracked_index(tracked.template find_last_bit<true>());
		}

		[[nodiscard]] constexpr INDEX find_last_tracked_before(const INDEX end) const noexcept {
			return clamp_tracked_index(tracked.template find_last_bit_before<true>(end));
		}

		[[nodiscard]] constexpr INDEX find_last_tracked_at_or_before(const INDEX end) const noexcept {
			return clamp_tracked_index(tracked.template find_last_bit_at_or_before<true>(end));
		}

		[[nodiscard]] constexpr INDEX find_last_untracked() const noexcept {
			return clamp_tracked_index(tracked.template find_last_bit_at_or_before<false>(Base::get_capacity() - 1));
		}

		[[nodiscard]] constexpr INDEX find_last_untracked_before(const INDEX end) const noexcept {
			return clamp_tracked_index(tracked.template find_last_bit_before<false>(end));
		}

		[[nodiscard]] constexpr INDEX find_last_untracked_at_or_before(const INDEX end) const noexcept {
			return clamp_tracked_index(tracked.template find_last_bit_at_or_before<false>(end));
		}

		[[nodiscard]] constexpr bool is_tracking(const INDEX index) const noexcept {
			require(index < Base::get_capacity());
			return tracked.get_bit_at(index);
		}

		constexpr void track(const INDEX index) noexcept {
			require(index < Base::get_capacity());
			tracked.set_bit_at(index);
		}

		constexpr void untrack(const INDEX index) noexcept {
			require(index < Base::get_capacity());
			tracked.reset_bit_at(index);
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

		constexpr void empty() noexcept {
			destroy();
			tracked.zero();
			Base::set_size(0);
		}

		constexpr void expand(const float ratio = 1.5)
			noexcept (noexcept(grow(Math::ceiling(Base::get_capacity() * ratio))))
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Math::ceiling(Base::get_capacity() * ratio));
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

		constexpr void resize(const INDEX newCapacity)
			noexcept (noexcept(grow(newCapacity)) && noexcept(shrink(newCapacity)))
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			if (newCapacity > capacity)
				grow(newCapacity);
			else if (newCapacity < capacity)
				shrink(newCapacity);
		}

		constexpr void shrink(const INDEX newCapacity)
			noexcept (noexcept(helper_resize<ResizeOperation::SHRINK>(newCapacity)))
			requires is_dynamic
		{
			helper_resize<ResizeOperation::SHRINK>(newCapacity);
		}

#pragma endregion

		[[nodiscard]] static bool run_tests()
			requires (is_dynamic
				&& requires { T{ 1 }; { T{ 1 } == T{ 1 } } -> std::convertible_to<bool>; })
		{
			TrackedContainer container(8);
			construct_at(container.get_data() + 2, T{ 1 });
			construct_at(container.get_data() + 5, T{ 2 });
			container.track(2);
			container.track(5);
			container.set_size(2);
			if (!container.is_tracking(2) || !container.is_tracking(5)
				|| container.find_first_tracked() != 2 || container.find_last_tracked() != 5
				|| container.find_first_tracked_after(2) != 5
				|| container.find_first_tracked_at_or_after(3) != 5
				|| container.find_first_untracked() != 0 || container.find_last_untracked() != 7
				|| container.find_first_untracked_after(2) != 3
				|| container.find_first_untracked_at_or_after(5) != 6
				|| container.find_last_tracked_before(5) != 2
				|| container.find_last_tracked_at_or_before(4) != 2
				|| container.find_last_untracked_before(5) != 4
				|| container.find_last_untracked_at_or_before(4) != 4)
				return false;

			container.untrack(2);
			destroy_at(container.get_data() + 2);
			container.set_size(1);
			if (container.is_tracking(2) || container.find_first_tracked() != 5)
				return false;

			container.empty();
			if (!container.is_empty() || container.is_tracking(5))
				return false;
			container.reserve(16);
			container.resize(12);
			container.shrink(8);
			return container.get_capacity() == 8;
		}

#pragma endregion

	};

}
