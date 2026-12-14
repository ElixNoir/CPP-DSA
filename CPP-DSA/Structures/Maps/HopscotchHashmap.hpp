#pragma once

#include "../../Algorithms/Memory/hash.hpp"
#include "../Arenas/TrackedContainer.hpp"

namespace DSA {

	template <concepts::ContainerPolicy ContainerPolicy, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class HopscotchHashmap : public TrackedContainer<ContainerPolicy, T_> {
	public:

#pragma region Definitions

		using Base = TrackedContainer<ContainerPolicy, T_>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;

		constexpr static bool is_dynamic = Base::is_dynamic;

		constexpr static INDEX invalid_index = Base::invalid_index;

#pragma endregion

	protected:

#pragma region Properties

		Base::Tracked neighborhoods;

#pragma endregion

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

		constexpr static void construct_relocated(T* const destination, T& source) {
			if constexpr (std::is_nothrow_move_constructible_v<T> || !std::is_copy_constructible_v<T>)
				move_construct_at(destination, source);
			else
				copy_construct_at(destination, source);
		}

		[[nodiscard]] constexpr static INDEX find_place(T* const data, Base::Tracked& states, uint64_t* const begins,
			const INDEX capacity, const INDEX begin)
		{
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
					const uint64_t bitmask = begins[candidateBegin];
					for (INDEX offset = back; offset > 0; --offset) {
						const INDEX sourceOffset = offset - 1;
						if ((bitmask & (uint64_t{1} << sourceOffset)) == 0)
							continue;
						const INDEX source = wrap(candidateBegin, sourceOffset, capacity);
						construct_relocated(data + empty, data[source]);
						if constexpr (!std::is_trivially_destructible_v<T>)
							destroy_at(data + source);
						states.reset_bit_at(source);
						states.set_bit_at(empty);
						begins[candidateBegin] = (bitmask & ~(uint64_t{1} << sourceOffset)) | (uint64_t{1} << back);
						empty = source;
						relocated = true;
						break;
					}
				}
				if (!relocated)
					return invalid_index;
			}
			return empty;
		}

		template <ResizeOperation RESIZE_OPERATION>
			requires (RESIZE_OPERATION == ResizeOperation::GROW ||
				RESIZE_OPERATION == ResizeOperation::SHRINK)
		constexpr void helper_resize(const INDEX requestedCapacity)
			requires is_dynamic
		{
			const INDEX oldCapacity = Base::get_capacity();
			const INDEX size = Base::get_size();

			assert(requestedCapacity != 0, "'requestedCapacity'==0");
			assert(requestedCapacity >= size, "'requestedCapacity'<'size'");

			if constexpr (RESIZE_OPERATION == ResizeOperation::GROW)
				assert(requestedCapacity > oldCapacity,
					"GROW:'requestedCapacity'<='oldCapacity'");
			else
				assert(requestedCapacity < oldCapacity,
					"SHRINK:'requestedCapacity'>='oldCapacity'");

			// ...
		}

		constexpr void helper_resize(const INDEX requestedCapacity) requires is_dynamic {
			const INDEX oldCapacity = Base::get_capacity();
			const INDEX size = Base::get_size();
			const INDEX capacity = requestedCapacity < size ? size : requestedCapacity;
			const INDEX targetCapacity = capacity == 0 ? 1 : capacity;
			if (targetCapacity == oldCapacity)
				return;

			const INDEX wordCapacity = (targetCapacity + Bitmask<>::bit_count - 1) >> Bitmask<>::bit_shift;
			Base::grow_tracking(wordCapacity);
			if (targetCapacity > neighborhoods.get_capacity())
				neighborhoods.grow(targetCapacity);

			typename Base::Tracked newStates(wordCapacity);
			newStates.zero();
			typename Base::Tracked newNeighborhoods(targetCapacity);
			std::fill_n(newNeighborhoods.get_data(), targetCapacity, uint64_t{0});
			T* const newData = ALLOCATOR::allocate(targetCapacity);
			T* const oldData = Base::get_data();

			try {
				for (const INDEX oldIndex : Base::tracked.ones()) {
					if (oldIndex >= oldCapacity)
						continue;
					T& key = oldData[oldIndex];
					const INDEX begin = Algorithms::hash(key) % targetCapacity;
					const INDEX newIndex = find_place(newData, newStates, newNeighborhoods.get_data(), targetCapacity, begin);
					if (newIndex == targetCapacity)
						throw std::length_error("Hopscotch neighborhood is saturated");
					construct_relocated(newData + newIndex, key);
					newStates.set_bit_at(newIndex);
					newNeighborhoods.get(begin) |= uint64_t{1} << distance(begin, newIndex, targetCapacity);
				}
			}
			catch (...) {
				if constexpr (!std::is_trivially_destructible_v<T>)
					for (const INDEX index : newStates.ones())
						destroy_at(newData + index);
				ALLOCATOR::deallocate(newData);
				throw;
			}

			if constexpr (!std::is_trivially_destructible_v<T>)
				for (const INDEX index : Base::tracked.ones())
					if (index < oldCapacity)
						destroy_at(oldData + index);
			Base::tracked.zero();
			for (const INDEX index : newStates.ones())
				Base::track(index);
			neighborhoods.zero();
			std::copy_n(newNeighborhoods.get_data(), targetCapacity, neighborhoods.get_data());
			ALLOCATOR::deallocate(oldData);
			Base::set_capacity(targetCapacity);
			Base::set_data(newData);
		}

	public:

#pragma region Constructors

		using Base::Base;

		constexpr HopscotchHashmap() noexcept : Base(), neighborhoods() {}

		constexpr explicit HopscotchHashmap(const INDEX initialCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
			: Base(initialCapacity), neighborhoods(initialCapacity)
		{
			neighborhoods.zero();
		}

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr INDEX find(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();

			assert(capacity > 0, "'capacity'<=0");

			const INDEX begin = Algorithms::hash(key) % capacity;
			const INDEX count = limit(capacity);
			const auto bitmask = neighborhoods.get(begin);
			const T* const data = Base::get_data();

			const INDEX remaining = capacity - begin;
			const INDEX firstCount = count < remaining ? count : remaining;

			//const INDEX end = begin + bitmask.index_of_trailing_zero();
			for (INDEX offset = 0; offset < firstCount; ++offset) {
				if (bitmask.get(offset) == 0)
					continue;
				if (const INDEX index = begin + offset; Base::is_tracking(index) && key == data[index])
					return index;
			}

			for (INDEX offset = firstCount; offset < count; ++offset) {
				if (bitmask.get(offset) == 0)
					continue;
				if (const INDEX index = offset - remaining; Base::is_tracking(index) && key == data[index])
					return index;
			}

			return invalid_index;
		}

		[[nodiscard]] constexpr INDEX find_occupied(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();

			assert(capacity > 0, "'capacity'<=0");

			const INDEX begin = Algorithms::hash(key) % capacity;
			const INDEX count = limit(capacity);
			const auto bitmask = neighborhoods.get(begin);
			const T* const data = Base::get_data();

			const INDEX remaining = capacity - begin;
			const INDEX firstCount = count < remaining ? count : remaining;

			//const INDEX end = begin + bitmask.index_of_trailing_zero();
			for (INDEX offset = 0; offset < firstCount; ++offset) {
				if (bitmask.get(offset) == 0)
					continue;
				if (const INDEX index = begin + offset; key == data[index])
					return index;
			}

			for (INDEX offset = firstCount; offset < count; ++offset) {
				if (bitmask.get(offset) == 0)
					continue;
				if (const INDEX index = offset - remaining; key == data[index])
					return index;
			}

			return invalid_index;
		}

		[[nodiscard]] constexpr INDEX find_unoccupied(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();

			assert(capacity > 0, "'capacity'<=0");

			const INDEX begin = Algorithms::hash(key) % capacity;
			const int bitIndex = neighborhoods.get(Algorithms::hash(key) % capacity).index_of_trailing_zero();
			if (bitIndex == Base::bit_count)
				return invalid_index;
			return begin + bitIndex;
		}

		/// @details Use @ref upsert instead if you're unsure if the key already exists in this map.
		/// @see upsert(const T&)
		constexpr INDEX insert(const T& key)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			const INDEX capacity = Base::get_capacity();

			assert(capacity > 0, "'capacity'<=0");

			const INDEX begin = Algorithms::hash(key) % capacity;
			const INDEX index = find_place(Base::get_data(), Base::tracked, neighborhoods.get_data(), capacity, begin);
			if (index == capacity)
				return capacity;

			copy_construct_at(Base::get_data() + index, key);
			neighborhoods.get(begin) |= uint64_t{1} << distance(begin, index, capacity);
			Base::tracked.set_bit_at(index);
			Base::set_size(Base::get_size() + 1);

			return index;
		}

		/// @details Use @ref upsert instead if you're unsure if the key already exists in this map.
		/// @see upsert(T&&)
		constexpr INDEX insert(T&& key)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			const INDEX capacity = Base::get_capacity();

			assert(capacity > 0, "'capacity'<=0");

			const INDEX begin = Algorithms::hash(key) % capacity;
			const INDEX index = find_place(Base::get_data(), Base::tracked, neighborhoods.get_data(), capacity, begin);
			if (index == capacity)
				return capacity;

			move_construct_at(Base::get_data() + index, key);
			neighborhoods.get(begin) |= uint64_t{1} << distance(begin, index, capacity);
			Base::tracked.set_bit_at(index);
			Base::set_size(Base::get_size() + 1);

			return index;
		}

		[[nodiscard]] constexpr bool can_insert_at(const INDEX index) const noexcept {
			return !Base::is_tracking(index);
		}

		constexpr void insert_at(const T& key, const INDEX index)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			const INDEX capacity = Base::get_capacity();

			assert(index < capacity, "'index'>='capacity'");

			const INDEX begin = Algorithms::hash(key) % capacity;
			const INDEX offset = distance(begin, index, capacity);
			if (offset >= limit(capacity))
				return invalid_index;

			copy_construct_at(Base::get_data() + index, key);
			neighborhoods.get(begin) |= uint64_t{1} << offset;
			Base::tracked.set_bit_at(index);
			Base::set_size(Base::get_size() + 1);
		}

		constexpr void insert_at(T&& key, const INDEX index)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			const INDEX capacity = Base::get_capacity();

			assert(index < capacity, "'index'>='capacity'");

			const INDEX begin = Algorithms::hash(key) % capacity;
			const INDEX offset = distance(begin, index, capacity);
			if (offset >= limit(capacity))
				return capacity;

			move_construct_at(Base::get_data() + index, key);
			neighborhoods.get(begin) |= uint64_t{1} << offset;
			Base::tracked.set_bit_at(index);
			Base::set_size(Base::get_size() + 1);
		}

		constexpr void remove(const T& key) noexcept {
			remove_at(find_occupied(key));
		}

		[[nodiscard]] constexpr bool can_remove_at(const INDEX index) const noexcept {
			return Base::is_tracking(index);
		}

		constexpr void remove_at(const INDEX index) noexcept {
			assert(index < Base::get_capacity(), "'index'>='capacity'");

			const INDEX capacity = Base::get_capacity();
			if (!Base::tracked.get_bit_at(index))
				return;

			T* const data = Base::get_data();
			const INDEX begin = Algorithms::hash(data[index]) % capacity;
			const INDEX offset = distance(begin, index, capacity);
			neighborhoods.get(begin) &= ~(uint64_t{1} << offset);
			Base::tracked.reset_bit_at(index);
			if constexpr (!std::is_trivially_destructible_v<T>)
				destroy_at(data + index);
			Base::set_size(Base::get_size() - 1);
		}

		constexpr INDEX upsert(const T& key)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			const INDEX index = find_occupied(key);
			return index == Base::get_capacity() ? insert_at(key, index) : index;
		}

		constexpr INDEX upsert(T&& key)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			const INDEX index = find_occupied(key);
			return index == Base::get_capacity() ? insert_at(std::forward<T>(key), index) : index;
		}

#pragma region Memory Management

		constexpr void double_capacity()
			noexcept (concepts::ReallocatableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			grow(capacity == 0 ? 1 : capacity << 1);
		}

		constexpr void empty() noexcept {
			Base::empty();
			std::fill_n(neighborhoods.get_data(), neighborhoods.get_capacity(), uint64_t{0});
		}

		[[nodiscard]] constexpr bool should_grow() const noexcept {
			const INDEX capacity = Base::get_capacity();
			return capacity == 0 || static_cast<double>(Base::get_size()) / capacity > 0.8;
		}

		constexpr void grow(const INDEX newCapacity)
			noexcept (concepts::ReallocatableStorage<Base>)
			requires is_dynamic
		{
			helper_resize(newCapacity);
		}

		constexpr void reserve(const INDEX newCapacity)
			noexcept (concepts::ReallocatableStorage<Base>)
			requires is_dynamic
		{
			if (newCapacity > Base::get_capacity())
				grow(newCapacity);
		}

		constexpr void resize(const INDEX newCapacity)
			noexcept (concepts::ReallocatableStorage<Base>)
			requires is_dynamic
		{
			if (newCapacity >= Base::get_capacity())
				grow(newCapacity);
			else
				shrink(newCapacity);
		}

		constexpr void shrink(const INDEX newCapacity)
			noexcept (concepts::ReallocatableStorage<Base>)
			requires is_dynamic
		{
			helper_resize(newCapacity);
		}

		constexpr void shrink_to_fit()
			noexcept (concepts::ReallocatableStorage<Base>)
			requires is_dynamic
		{
			resize(Base::get_size());
		}

#pragma endregion

#pragma endregion

	};

}