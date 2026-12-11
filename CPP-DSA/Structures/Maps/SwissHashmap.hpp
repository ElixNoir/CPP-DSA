#pragma once

#include "../../Algorithms/Memory/hash.hpp"
#include "../Arenas/TrackedContainer.hpp"

#include <algorithm>
#include <cstdint>
#include <type_traits>

namespace DSA {

	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class SwissHashmap : public TrackedContainer<CONTAINER_POLICY, T_> {
	public:

#pragma region Definitions

		using Base = TrackedContainer<CONTAINER_POLICY, T_>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;
		using Controls = Collection<CONTAINER_POLICY, uint8_t>;

		constexpr static bool is_dynamic = Base::is_dynamic;
		constexpr static INDEX group_width = 16;
		constexpr static uint8_t empty_control = 0x80;
		constexpr static uint8_t deleted_control = 0xFE;

#pragma endregion

	protected:
		Controls controls;

		static constexpr INDEX wrap(const INDEX start, const INDEX offset, const INDEX capacity) noexcept {
			const INDEX remaining = capacity - start;
			return offset >= remaining ? offset - remaining : start + offset;
		}

		static constexpr uint8_t fingerprint(const uint64_t hash) noexcept {
			return static_cast<uint8_t>(hash & 0x7F);
		}

		static void construct_relocated(T* const destination, T& source) {
			if constexpr (std::is_nothrow_move_constructible_v<T> || !std::is_copy_constructible_v<T>)
				move_construct_at(destination, source);
			else
				copy_construct_at(destination, source);
		}

		static INDEX find_rehash_slot(const uint8_t* const controlData, const INDEX capacity, const INDEX start) noexcept {
			for (INDEX distance = 0; distance < capacity; ++distance) {
				const INDEX index = wrap(start, distance, capacity);
				if (controlData[index] == empty_control)
					return index;
			}
			return capacity;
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
			if (targetCapacity > controls.get_capacity())
				controls.grow(targetCapacity);

			typename Base::TRACKED newStates(wordCapacity);
			newStates.zero();
			Controls newControls(targetCapacity);
			std::fill_n(newControls.get_data(), targetCapacity, empty_control);
			T* const newData = ALLOCATOR::allocate(targetCapacity);
			T* const oldData = Base::get_data();

			try {
				for (const INDEX oldIndex : Base::tracked.ones()) {
					if (oldIndex >= oldCapacity)
						continue;
					T& key = oldData[oldIndex];
					const uint64_t hash = Algorithms::hash(key);
					const INDEX start = static_cast<INDEX>(hash % targetCapacity);
					const INDEX newIndex = find_rehash_slot(newControls.get_data(), targetCapacity, start);
					if (newIndex == targetCapacity)
						throw std::length_error("Swiss hashmap has no free rehash slot");
					construct_relocated(newData + newIndex, key);
					newStates.set_bit_at(newIndex);
					newControls.get(newIndex) = fingerprint(hash);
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
			std::fill_n(controls.get_data(), controls.get_capacity(), empty_control);
			std::copy_n(newControls.get_data(), targetCapacity, controls.get_data());
			ALLOCATOR::deallocate(oldData);
			Base::set_capacity(targetCapacity);
			Base::set_data(newData);
		}

	public:
		using Base::Base;

		SwissHashmap() : Base(), controls() {
			std::fill_n(controls.get_data(), controls.get_capacity(), empty_control);
		}

		SwissHashmap(const INDEX initialCapacity)
			requires is_dynamic
			: Base(initialCapacity), controls(initialCapacity)
		{
			std::fill_n(controls.get_data(), controls.get_capacity(), empty_control);
		}

		[[nodiscard]] INDEX find_occupied(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();
			if (capacity == 0)
				return capacity;
			const uint64_t hash = Algorithms::hash(key);
			const INDEX start = static_cast<INDEX>(hash % capacity);
			const uint8_t keyFingerprint = fingerprint(hash);
			const T* const data = Base::get_data();

			for (INDEX group = 0; group < capacity; group += group_width) {
				const INDEX groupSize = capacity - group < group_width ? capacity - group : group_width;
				for (INDEX lane = 0; lane < groupSize; ++lane) {
					const INDEX index = wrap(start, group + lane, capacity);
					const uint8_t control = controls.get(index);
					if (control == empty_control)
						return capacity;
					if (control == keyFingerprint && Base::tracked.get_bit_at(index) && key == data[index])
						return index;
				}
			}
			return capacity;
		}

		[[nodiscard]] INDEX find_unoccupied(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();
			if (capacity == 0)
				return capacity;
			const INDEX start = static_cast<INDEX>(Algorithms::hash(key) % capacity);
			INDEX firstDeleted = capacity;
			for (INDEX distance = 0; distance < capacity; ++distance) {
				const INDEX index = wrap(start, distance, capacity);
				const uint8_t control = controls.get(index);
				if (control == deleted_control && firstDeleted == capacity)
					firstDeleted = index;
				else if (control == empty_control)
					return firstDeleted == capacity ? index : firstDeleted;
			}
			return firstDeleted;
		}

		INDEX insert(const T& key) {
			const INDEX capacity = Base::get_capacity();
			const INDEX existing = find_occupied(key);
			if (existing != capacity)
				return existing;
			const INDEX index = find_unoccupied(key);
			if (index == capacity)
				return capacity;
			const uint8_t keyFingerprint = fingerprint(Algorithms::hash(key));
			copy_construct_at(Base::get_data() + index, key);
			Base::tracked.set_bit_at(index);
			controls.get(index) = keyFingerprint;
			Base::set_size(Base::get_size() + 1);
			return index;
		}

		INDEX insert(T&& key) {
			const INDEX capacity = Base::get_capacity();
			const INDEX existing = find_occupied(key);
			if (existing != capacity)
				return existing;
			const INDEX index = find_unoccupied(key);
			if (index == capacity)
				return capacity;
			const uint8_t keyFingerprint = fingerprint(Algorithms::hash(key));
			move_construct_at(Base::get_data() + index, key);
			Base::tracked.set_bit_at(index);
			controls.get(index) = keyFingerprint;
			Base::set_size(Base::get_size() + 1);
			return index;
		}

		INDEX insert_at(const T& key, const INDEX index) {
			const INDEX capacity = Base::get_capacity();
			if (index >= capacity || Base::tracked.get_bit_at(index) || find_unoccupied(key) != index)
				return capacity;
			const uint8_t keyFingerprint = fingerprint(Algorithms::hash(key));
			copy_construct_at(Base::get_data() + index, key);
			Base::tracked.set_bit_at(index);
			controls.get(index) = keyFingerprint;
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
			if constexpr (!std::is_trivially_destructible_v<T>)
				destroy_at(Base::get_data() + index);
			Base::tracked.reset_bit_at(index);
			controls.get(index) = deleted_control;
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
			std::fill_n(controls.get_data(), controls.get_capacity(), empty_control);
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