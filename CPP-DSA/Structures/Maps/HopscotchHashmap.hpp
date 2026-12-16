#pragma once

#include "../../Algorithms/Memory/hash.hpp"
#include "../Arenas/TrackedContainer.hpp"

namespace DSA {

	/**
	 * @brief A hopscotch hash table that tracks occupied slots and neighborhood membership.
	 *
	 * @tparam ContainerPolicy Storage policy for keys and neighborhood bitmasks.
	 * @tparam T_ Key type; its destructor must not throw.
	 */
	template <concepts::ContainerPolicy ContainerPolicy, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class HopscotchHashmap : public TrackedContainer<ContainerPolicy, T_> {
	public:

#pragma region Definitions

		using Base = TrackedContainer<ContainerPolicy, T_>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;
		using Neighborhoods = Collection<ContainerPolicy, Bitmask<>>;

		constexpr static bool is_dynamic = Base::is_dynamic;

		constexpr static INDEX invalid_index = Base::invalid_index;

		constexpr static bool is_nothrow_relocatable =
			noexcept(Algorithms::hash(std::declval<const T&>())) &&
			(std::is_nothrow_move_constructible_v<T> || std::is_nothrow_copy_constructible_v<T>);
		constexpr static bool is_nothrow_equal = requires(const T& left, const T& right) {
			{ left == right } noexcept -> std::convertible_to<bool>;
		};

#pragma endregion

	protected:

#pragma region Properties

		Neighborhoods neighborhoods;

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr static INDEX wrap(const INDEX start, const INDEX offset, const INDEX capacity) noexcept {
			const INDEX remaining = capacity - start;
			return offset >= remaining ? offset - remaining : start + offset;
		}

		[[nodiscard]] constexpr static INDEX distance(const INDEX begin, const INDEX slot, const INDEX capacity) noexcept {
			return slot >= begin ? slot - begin : (capacity - begin) + slot;
		}

		[[nodiscard]] constexpr static INDEX limit(const INDEX capacity) noexcept {
			return capacity < Base::bit_count ? capacity : Base::bit_count;
		}

		constexpr static void construct_relocated(T* const destination, T& source)
			noexcept (std::is_nothrow_move_constructible_v<T> || std::is_nothrow_copy_constructible_v<T>) {
			if constexpr (std::is_nothrow_move_constructible_v<T> || !std::is_copy_constructible_v<T>)
				move_construct_at(destination, source);
			else
				copy_construct_at(destination, source);
		}

		[[nodiscard]] constexpr static INDEX find_place(T* const data, Base::Tracked& states, Bitmask<>* const begins,
			const INDEX capacity, const INDEX begin)
			noexcept (is_nothrow_relocatable)
		{
			require(data != nullptr);
			INDEX empty = capacity;
			for (INDEX offset = 0; offset < capacity; ++offset) {
				const INDEX slot = wrap(begin, offset, capacity);
				if (!states.get_bit_at(slot)) {
					empty = slot;
					break;
				}
			}
			if (empty == capacity)
				return invalid_index;

			while (distance(begin, empty, capacity) >= limit(capacity)) {
				bool relocated = false;
				for (INDEX back = limit(capacity) - 1; back > 0 && !relocated; --back) {
					const INDEX candidateBegin = empty >= back ? empty - back : capacity - (back - empty);
					const int sourceIndex = begins[candidateBegin].index_of_leading_one_at_or_after(back - 1);
					if (sourceIndex == 0)
						continue;
					const auto sourceOffset = static_cast<INDEX>(sourceIndex - 1);
					const INDEX source = wrap(candidateBegin, sourceOffset, capacity);
					construct_relocated(data + empty, data[source]);
					if constexpr (!std::is_trivially_destructible_v<T>)
						destroy_at(data + source);
					states.reset_bit_at(source);
					states.set_bit_at(empty);
					begins[candidateBegin].reset(sourceOffset);
					begins[candidateBegin].set(back);
					empty = source;
					relocated = true;
				}
				if (!relocated)
					return invalid_index;
			}
			return empty;
		}

		template <ResizeOperation RESIZE_OPERATION>
			requires (RESIZE_OPERATION == ResizeOperation::GROW || RESIZE_OPERATION == ResizeOperation::SHRINK)
		constexpr void helper_resize(const INDEX newCapacity)
			noexcept(concepts::NothrowResizableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			if constexpr (RESIZE_OPERATION == ResizeOperation::GROW)
				require(newCapacity > capacity);
			else
				require(newCapacity < capacity);

			[[maybe_unused]] const INDEX size = Base::get_size();
			const INDEX targetCapacity = newCapacity == 0 ? 1 : newCapacity; require(targetCapacity > size);

			const INDEX wordCapacity = Base::get_bitset_capacity(targetCapacity);
			if (wordCapacity > Base::tracked.get_capacity())
				Base::tracked.grow(wordCapacity);
			if (targetCapacity > neighborhoods.get_capacity())
				neighborhoods.grow(targetCapacity);

			typename Base::Tracked newStates(wordCapacity);
			newStates.zero();
			Neighborhoods newNeighborhoods(targetCapacity);
			std::fill_n(newNeighborhoods.get_data(), targetCapacity, Bitmask<>{0});
			T* const newData = ALLOCATOR::allocate(targetCapacity);
			T* const oldData = Base::get_data();

			const auto relocate = [&]() constexpr {
				for (const INDEX oldIndex : Base::tracked.ones()) {
					if (oldIndex >= capacity)
						continue;
					T& key = oldData[oldIndex];
					const INDEX begin = Algorithms::hash(key) % targetCapacity;
					const INDEX newIndex = find_place(newData, newStates, newNeighborhoods.get_data(), targetCapacity, begin);
					if (newIndex == invalid_index)
						return false;
					construct_relocated(newData + newIndex, key);
					newStates.set_bit_at(newIndex);
					newNeighborhoods.get(begin).set(distance(begin, newIndex, targetCapacity));
				}
				return true;
			};
			const auto cleanup_new = [&]() constexpr noexcept {
				if constexpr (!std::is_trivially_destructible_v<T>) {
					for (const INDEX index : newStates.ones())
						destroy_at(newData + index);
				}
				ALLOCATOR::deallocate(newData);
			};

			bool relocated;
			if constexpr (is_nothrow_relocatable)
				relocated = relocate();
			else {
				try {
					relocated = relocate();
				}
				catch (...) {
					cleanup_new();
					throw;
				}
			}
			if (!relocated) {
				cleanup_new();
				return;
			}

			if constexpr (!std::is_trivially_destructible_v<T>) {
				for (const INDEX index : Base::tracked.ones())
					if (index < capacity)
						destroy_at(oldData + index);
			}
			Base::tracked.zero();
			for (const INDEX index : newStates.ones())
				Base::tracked.set_bit_at(index);
			neighborhoods.zero();
			std::copy_n(newNeighborhoods.get_data(), targetCapacity, neighborhoods.get_data());
			ALLOCATOR::deallocate(oldData);
			Base::set_capacity(targetCapacity);
			Base::set_data(newData);
		}

#pragma endregion

	public:

#pragma region Constructors

		using Base::Base;

		constexpr HopscotchHashmap() noexcept : Base(), neighborhoods() {
			if (neighborhoods.get_capacity() != 0)
				neighborhoods.zero();
		}

		constexpr explicit HopscotchHashmap(const INDEX initialCapacity)
			noexcept (noexcept(Base(initialCapacity)) && noexcept(Neighborhoods(initialCapacity)))
			requires is_dynamic
		: Base(initialCapacity), neighborhoods(initialCapacity)
		{
			if (initialCapacity != 0)
				neighborhoods.zero();
		}

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr INDEX find(const T& key) const noexcept (noexcept(Algorithms::hash(key)) && is_nothrow_equal) {
			const INDEX capacity = Base::get_capacity(); require(capacity > 0);
			const INDEX begin = Algorithms::hash(key) % capacity;
			const INDEX count = limit(capacity);
			const Bitmask<>& bitmask = neighborhoods.get(begin);
			const T* const data = Base::get_data(); require(data != nullptr);
			const INDEX remaining = capacity - begin;
			const INDEX firstCount = count < remaining ? count : remaining;

			for (INDEX offset = bitmask.index_of_trailing_one(); offset < firstCount;
				offset = bitmask.index_of_trailing_one_after(offset)) {
				if (const INDEX index = begin + offset; Base::is_tracking(index) && key == data[index])
					return index;
			}

			if (firstCount < count) {
				for (INDEX offset = bitmask.index_of_trailing_one_at_or_after(firstCount); offset < count;
					offset = bitmask.index_of_trailing_one_after(offset)) {
					if (const INDEX index = offset - remaining; Base::is_tracking(index) && key == data[index])
						return index;
				}
			}

			return invalid_index;
		}

		[[nodiscard]] constexpr INDEX find_occupied(const T& key) const noexcept (noexcept(Algorithms::hash(key)) && is_nothrow_equal) {
			const INDEX capacity = Base::get_capacity(); require(capacity > 0);
			const INDEX begin = Algorithms::hash(key) % capacity;
			const Bitmask<>& bitmask = neighborhoods.get(begin);
			const T* const data = Base::get_data(); require(data != nullptr);
			INDEX offset = bitmask.index_of_trailing_one();
			for (;;) {
				if (const INDEX index = wrap(begin, offset, capacity); key == data[index])
					return index;
				offset = bitmask.index_of_trailing_one_after(offset);
			}
			return invalid_index; // TODO: safety?
		}

		[[nodiscard]] constexpr INDEX find_unoccupied(const T& key) const noexcept (noexcept(Algorithms::hash(key))) {
			const INDEX capacity = Base::get_capacity(); require(capacity > 0);
			const INDEX begin = Algorithms::hash(key) % capacity;
			const Bitmask<>& neighborhood = neighborhoods.get(begin);
			for (int bitIndex = neighborhood.index_of_trailing_zero(); static_cast<INDEX>(bitIndex) < limit(capacity);
				bitIndex = neighborhood.index_of_trailing_zero_after(bitIndex)) {
				if (const INDEX index = wrap(begin, static_cast<INDEX>(bitIndex), capacity); !Base::is_tracking(index))
					return index;
			}
			return invalid_index;
		}

		/// @details Use @ref upsert instead if you're unsure if the key already exists in this map.
		/// @see upsert(const T&)
		constexpr INDEX insert(const T& key)
			noexcept (std::is_nothrow_copy_constructible_v<T> && is_nothrow_relocatable)
		{
			const INDEX capacity = Base::get_capacity(); require(capacity > 0);
			const INDEX begin = Algorithms::hash(key) % capacity;
			const INDEX index = find_place(Base::get_data(), Base::tracked, neighborhoods.get_data(), capacity, begin);
			if (Base::is_invalid_index(index))
				return invalid_index;

			copy_construct_at(Base::get_data() + index, key);
			neighborhoods.get(begin).set(distance(begin, index, capacity));
			Base::tracked.set_bit_at(index);
			Base::set_size(Base::get_size() + 1);

			return index;
		}

		/// @details Use @ref upsert instead if you're unsure if the key already exists in this map.
		/// @see upsert(T&&)
		constexpr INDEX insert(T&& key)
			noexcept (std::is_nothrow_move_constructible_v<T> && is_nothrow_relocatable)
		{
			const INDEX capacity = Base::get_capacity();
			require(capacity > 0);

			const INDEX begin = Algorithms::hash(key) % capacity;
			const INDEX index = find_place(Base::get_data(), Base::tracked, neighborhoods.get_data(), capacity, begin);
			if (Base::is_invalid_index(index))
				return invalid_index;

			move_construct_at(Base::get_data() + index, key);
			neighborhoods.get(begin).set(distance(begin, index, capacity));
			Base::tracked.set_bit_at(index);
			Base::set_size(Base::get_size() + 1);

			return index;
		}

		[[nodiscard]] constexpr bool can_insert_at(const INDEX index) const noexcept {
			return !Base::is_tracking(index);
		}

		constexpr INDEX insert_at(const T& key, const INDEX index)
			noexcept (std::is_nothrow_copy_constructible_v<T> && noexcept(Algorithms::hash(key)))
		{
			const INDEX capacity = Base::get_capacity();
			require(index < capacity);

			const INDEX begin = Algorithms::hash(key) % capacity;
			const INDEX offset = distance(begin, index, capacity);
			if (offset >= limit(capacity))
				return invalid_index;

			copy_construct_at(Base::get_data() + index, key);
			neighborhoods.get(begin).set(offset);
			Base::tracked.set_bit_at(index);
			Base::set_size(Base::get_size() + 1);
			return index;
		}

		constexpr INDEX insert_at(T&& key, const INDEX index)
			noexcept (std::is_nothrow_move_constructible_v<T> && noexcept(Algorithms::hash(key)))
		{
			const INDEX capacity = Base::get_capacity();
			require(index < capacity);

			const INDEX begin = Algorithms::hash(key) % capacity;
			const INDEX offset = distance(begin, index, capacity);
			if (offset >= limit(capacity))
				return invalid_index;

			move_construct_at(Base::get_data() + index, key);
			neighborhoods.get(begin).set(offset);
			Base::tracked.set_bit_at(index);
			Base::set_size(Base::get_size() + 1);
			return index;
		}

		constexpr void remove(const T& key) noexcept (noexcept(find_occupied(key)) && noexcept(remove_at(INDEX{}))) {
			remove_at(find_occupied(key));
		}

		[[nodiscard]] constexpr bool can_remove_at(const INDEX index) const noexcept {
			return Base::is_tracking(index);
		}

		constexpr void remove_at(const INDEX index) noexcept (noexcept(Algorithms::hash(std::declval<const T&>()))) {
			require(Base::is_tracking(index));
			const INDEX capacity = Base::get_capacity(); //require(capacity > 0);
			T* const data = Base::get_data(); require(data != nullptr);
			const INDEX begin = Algorithms::hash(data[index]) % capacity;
			neighborhoods.get(begin).reset(distance(begin, index, capacity));
			Base::untrack(index);
			if constexpr (!std::is_trivially_destructible_v<T>)
				destroy_at(data + index);
			Base::set_size(Base::get_size() - 1);
		}

		constexpr INDEX upsert(const T& key)
			noexcept (noexcept(find(key)) && noexcept(insert(key)))
		{
			const INDEX index = find(key);
			return index == invalid_index ? insert(key) : index;
		}

		constexpr INDEX upsert(T&& key)
			noexcept (noexcept(find(key)) && noexcept(insert(std::move(key))))
		{
			const INDEX index = find(key);
			return index == invalid_index ? insert(std::forward<T>(key)) : index;
		}

#pragma region Memory Management

		constexpr void double_capacity()
			noexcept (concepts::ReallocatableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Base::get_capacity() << 1);
		}

		constexpr void empty() noexcept {
			Base::empty();
			std::fill_n(neighborhoods.get_data(), neighborhoods.get_capacity(), Bitmask<>{0});
		}

		constexpr void expand(const float ratio = 1.5)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Math::ceiling(Base::get_capacity() * ratio));
		}

		[[nodiscard]] constexpr bool should_grow() const noexcept {
			return static_cast<double>(Base::get_size()) / Base::get_capacity() > 0.8;
		}

		constexpr void grow(const INDEX newCapacity)
			noexcept (concepts::ReallocatableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			helper_resize<ResizeOperation::GROW>(newCapacity);
		}

		constexpr void reserve(const INDEX newCapacity)
			noexcept (concepts::ReallocatableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			if (newCapacity > Base::get_capacity())
				grow(newCapacity);
		}

		constexpr void resize(const INDEX newCapacity)
			noexcept (concepts::ReallocatableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			if (newCapacity > capacity)
				grow(newCapacity);
			else if (newCapacity < capacity)
				shrink(newCapacity);
		}

		constexpr void shrink(const INDEX newCapacity)
			noexcept (concepts::ReallocatableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			helper_resize<ResizeOperation::SHRINK>(newCapacity);
		}

		constexpr void shrink_to_fit()
			noexcept (concepts::ReallocatableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			require(Base::get_size() > 0);
			shrink(Base::get_size());
		}

#pragma endregion

#pragma region Testing

		template <typename VALUE = T>
		[[nodiscard]] static bool run_tests()
			requires (is_dynamic
				&& requires { VALUE{ 1 }; { VALUE{ 1 } == VALUE{ 1 } } -> std::convertible_to<bool>; })
		{
			HopscotchHashmap map(16);
			const INDEX first = map.insert(VALUE{ 1 });
			const INDEX collision = map.insert(VALUE{ 17 });
			if (first == invalid_index || collision == invalid_index
				|| map.find(VALUE{ 1 }) != first || map.find_occupied(VALUE{ 17 }) != collision
				|| map.find_unoccupied(VALUE{ 33 }) == invalid_index || map.should_grow())
				return false;

			if (map.upsert(VALUE{ 1 }) != first || map.get_size() != 2)
				return false;
			map.grow(32);
			if (map.get_capacity() != 32 || map.find(VALUE{ 17 }) == invalid_index)
				return false;
			map.remove(VALUE{ 1 });
			if (map.find(VALUE{ 1 }) != invalid_index || map.find(VALUE{ 17 }) == invalid_index)
				return false;
			map.resize(16);
			if (map.get_capacity() != 16 || map.find(VALUE{ 17 }) == invalid_index)
				return false;
			map.empty();
			return map.get_size() == 0;
		}

#pragma endregion

#pragma endregion

	};

}