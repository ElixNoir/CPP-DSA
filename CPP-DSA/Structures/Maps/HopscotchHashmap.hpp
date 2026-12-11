#pragma once

#include "../../Algorithms/Memory/hash.hpp"
#include "../Arenas/TrackedContainer.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace DSA {

	template <concepts::ContainerPolicy ContainerPolicy, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class HopscotchHashmap : public TrackedContainer<ContainerPolicy, T_> {
	public:
		using Base = TrackedContainer<ContainerPolicy, T_>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;
		using Neighborhoods = Collection<ContainerPolicy, uint64_t>;

		constexpr static bool is_dynamic = Base::is_dynamic;
		constexpr static INDEX neighborhood_width = std::numeric_limits<uint64_t>::digits;

	protected:
		Neighborhoods neighborhoods;

		static constexpr INDEX wrap(const INDEX start, const INDEX offset, const INDEX capacity) noexcept {
			const INDEX remaining = capacity - start;
			return offset >= remaining ? offset - remaining : start + offset;
		}

		static constexpr INDEX distance(const INDEX home, const INDEX slot, const INDEX capacity) noexcept {
			return slot >= home ? slot - home : (capacity - home) + slot;
		}

		static constexpr INDEX limit(const INDEX capacity) noexcept {
			return capacity < neighborhood_width ? capacity : neighborhood_width;
		}

		static void construct_relocated(T* const destination, T& source) {
			if constexpr (std::is_nothrow_move_constructible_v<T> || !std::is_copy_constructible_v<T>)
				move_construct_at(destination, source);
			else
				copy_construct_at(destination, source);
		}

		static INDEX find_place(T* const data, typename Base::TRACKED& states, uint64_t* const homes,
			const INDEX capacity, const INDEX home)
		{
			INDEX empty = capacity;
			for (INDEX offset = 0; offset < capacity; ++offset) {
				const INDEX slot = wrap(home, offset, capacity);
				if (!states.get_bit_at(slot)) {
					empty = slot;
					break;
				}
			}
			if (empty == capacity)
				return capacity;

			while (distance(home, empty, capacity) >= limit(capacity)) {
				bool relocated = false;
				for (INDEX back = limit(capacity) - 1; back > 0 && !relocated; --back) {
					const INDEX candidateHome = empty >= back ? empty - back : capacity - (back - empty);
					const uint64_t bitmap = homes[candidateHome];
					for (INDEX offset = back; offset > 0; --offset) {
						const INDEX sourceOffset = offset - 1;
						if ((bitmap & (uint64_t{1} << sourceOffset)) == 0)
							continue;
						const INDEX source = wrap(candidateHome, sourceOffset, capacity);
						construct_relocated(data + empty, data[source]);
						if constexpr (!std::is_trivially_destructible_v<T>)
							destroy_at(data + source);
						states.reset_bit_at(source);
						states.set_bit_at(empty);
						homes[candidateHome] = (bitmap & ~(uint64_t{1} << sourceOffset)) | (uint64_t{1} << back);
						empty = source;
						relocated = true;
						break;
					}
				}
				if (!relocated)
					return capacity;
			}
			return empty;
		}

		void helper_resize(const INDEX requestedCapacity) requires is_dynamic {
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

			typename Base::TRACKED newStates(wordCapacity);
			newStates.zero();
			Neighborhoods newNeighborhoods(targetCapacity);
			std::fill_n(newNeighborhoods.get_data(), targetCapacity, uint64_t{0});
			T* const newData = ALLOCATOR::allocate(targetCapacity);
			T* const oldData = Base::get_data();

			try {
				for (const INDEX oldIndex : Base::tracked.ones()) {
					if (oldIndex >= oldCapacity)
						continue;
					T& key = oldData[oldIndex];
					const INDEX home = Algorithms::hash(key) % targetCapacity;
					const INDEX newIndex = find_place(newData, newStates, newNeighborhoods.get_data(), targetCapacity, home);
					if (newIndex == targetCapacity)
						throw std::length_error("Hopscotch neighborhood is saturated");
					construct_relocated(newData + newIndex, key);
					newStates.set_bit_at(newIndex);
					newNeighborhoods.get(home) |= uint64_t{1} << distance(home, newIndex, targetCapacity);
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
				Base::tracked.set_bit_at(index);
			std::fill_n(neighborhoods.get_data(), neighborhoods.get_capacity(), uint64_t{0});
			std::copy_n(newNeighborhoods.get_data(), targetCapacity, neighborhoods.get_data());
			ALLOCATOR::deallocate(oldData);
			Base::set_capacity(targetCapacity);
			Base::set_data(newData);
		}

	public:
		using Base::Base;

		HopscotchHashmap() : Base(), neighborhoods() {
			std::fill_n(neighborhoods.get_data(), neighborhoods.get_capacity(), uint64_t{0});
		}

		HopscotchHashmap(const INDEX initialCapacity)
			requires is_dynamic
			: Base(initialCapacity), neighborhoods(initialCapacity)
		{
			std::fill_n(neighborhoods.get_data(), neighborhoods.get_capacity(), uint64_t{0});
		}

		[[nodiscard]] INDEX find_occupied(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();
			if (capacity == 0)
				return capacity;
			const INDEX home = Algorithms::hash(key) % capacity;
			const uint64_t bitmap = neighborhoods.get(home);
			const T* const data = Base::get_data();
			for (INDEX offset = 0; offset < limit(capacity); ++offset) {
				if ((bitmap & (uint64_t{1} << offset)) == 0)
					continue;
				const INDEX index = wrap(home, offset, capacity);
				if (Base::tracked.get_bit_at(index) && key == data[index])
					return index;
			}
			return capacity;
		}

		[[nodiscard]] INDEX find_unoccupied(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();
			if (capacity == 0)
				return capacity;
			const INDEX home = Algorithms::hash(key) % capacity;
			for (INDEX offset = 0; offset < limit(capacity); ++offset) {
				const INDEX index = wrap(home, offset, capacity);
				if (!Base::tracked.get_bit_at(index))
					return index;
			}
			return capacity;
		}

		INDEX insert(const T& key) {
			const INDEX capacity = Base::get_capacity();
			const INDEX existing = find_occupied(key);
			if (existing != capacity)
				return existing;
			if (capacity == 0)
				return capacity;

			const INDEX home = Algorithms::hash(key) % capacity;
			const INDEX index = find_place(Base::get_data(), Base::tracked, neighborhoods.get_data(), capacity, home);
			if (index == capacity)
				return capacity;
			copy_construct_at(Base::get_data() + index, key);
			Base::tracked.set_bit_at(index);
			neighborhoods.get(home) |= uint64_t{1} << distance(home, index, capacity);
			Base::set_size(Base::get_size() + 1);
			return index;
		}

		INDEX insert(T&& key) {
			const INDEX capacity = Base::get_capacity();
			const INDEX existing = find_occupied(key);
			if (existing != capacity)
				return existing;
			if (capacity == 0)
				return capacity;

			const INDEX home = Algorithms::hash(key) % capacity;
			const INDEX index = find_place(Base::get_data(), Base::tracked, neighborhoods.get_data(), capacity, home);
			if (index == capacity)
				return capacity;
			move_construct_at(Base::get_data() + index, key);
			Base::tracked.set_bit_at(index);
			neighborhoods.get(home) |= uint64_t{1} << distance(home, index, capacity);
			Base::set_size(Base::get_size() + 1);
			return index;
		}

		INDEX insert_at(const T& key, const INDEX index) {
			const INDEX capacity = Base::get_capacity();
			if (index >= capacity || Base::tracked.get_bit_at(index))
				return capacity;
			const INDEX home = Algorithms::hash(key) % capacity;
			const INDEX offset = distance(home, index, capacity);
			if (offset >= limit(capacity))
				return capacity;
			copy_construct_at(Base::get_data() + index, key);
			Base::tracked.set_bit_at(index);
			neighborhoods.get(home) |= uint64_t{1} << offset;
			Base::set_size(Base::get_size() + 1);
			return index;
		}

		void remove(const T& key) noexcept {
			remove_at(find_occupied(key));
		}

		void remove_at(const INDEX index) noexcept {
			const INDEX capacity = Base::get_capacity();
			if (index >= capacity || !Base::tracked.get_bit_at(index))
				return;
			T* const data = Base::get_data();
			const INDEX home = Algorithms::hash(data[index]) % capacity;
			const INDEX offset = distance(home, index, capacity);
			neighborhoods.get(home) &= ~(uint64_t{1} << offset);
			Base::tracked.reset_bit_at(index);
			if constexpr (!std::is_trivially_destructible_v<T>)
				destroy_at(data + index);
			Base::set_size(Base::get_size() - 1);
		}

		INDEX upsert(const T& key) {
			const INDEX index = find_occupied(key);
			return index == Base::get_capacity() ? insert(key) : index;
		}

		INDEX upsert(T&& key) {
			const INDEX index = find_occupied(key);
			return index == Base::get_capacity() ? insert(std::move(key)) : index;
		}

		void empty() noexcept {
			Base::empty();
			std::fill_n(neighborhoods.get_data(), neighborhoods.get_capacity(), uint64_t{0});
		}

		[[nodiscard]] bool should_grow() const noexcept {
			const INDEX capacity = Base::get_capacity();
			return capacity == 0 || static_cast<double>(Base::get_size()) / capacity > 0.8;
		}

		void grow(const INDEX newCapacity) requires is_dynamic {
			if (newCapacity > Base::get_capacity())
				helper_resize(newCapacity);
		}

		void reserve(const INDEX newCapacity) requires is_dynamic {
			if (newCapacity > Base::get_capacity())
				grow(newCapacity);
		}

		void resize(const INDEX newCapacity) requires is_dynamic {
			if (newCapacity >= Base::get_capacity())
				grow(newCapacity);
			else
				shrink(newCapacity);
		}

		void shrink(const INDEX newCapacity) requires is_dynamic {
			helper_resize(newCapacity);
		}

		void double_capacity() requires is_dynamic {
			const INDEX capacity = Base::get_capacity();
			grow(capacity == 0 ? 1 : capacity << 1);
		}

		void shrink_to_fit() requires is_dynamic {
			resize(Base::get_size());
		}

	};

}