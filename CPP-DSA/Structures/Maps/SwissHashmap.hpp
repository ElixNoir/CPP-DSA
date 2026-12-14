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

		constexpr static INDEX invalid_index = Base::invalid_index;

		constexpr static INDEX group_width = 16;
		constexpr static uint8_t empty_control = 0x80;
		constexpr static uint8_t deleted_control = 0xFE;

#pragma endregion

	protected:

#pragma region Properties

		Controls controls;

#pragma endregion

		static constexpr INDEX wrap(const INDEX start, const INDEX offset, const INDEX capacity) noexcept {
			const INDEX remaining = capacity - start;
			return offset >= remaining ? offset - remaining : start + offset;
		}

		static constexpr uint8_t fingerprint(const uint64_t hash) noexcept {
			return static_cast<uint8_t>(hash & 0x7F);
		}

		constexpr static void construct_relocated(T* const destination, T& source) {
			if constexpr (std::is_nothrow_move_constructible_v<T> || !std::is_copy_constructible_v<T>)
				move_construct_at(destination, source);
			else
				copy_construct_at(destination, source);
		}

		constexpr static INDEX find_rehash_slot(const uint8_t* const controlData, const INDEX capacity, const INDEX start) noexcept {
			for (INDEX distance = 0; distance < capacity; ++distance) {
				const INDEX index = wrap(start, distance, capacity);
				if (controlData[index] == empty_control)
					return index;
			}
			return capacity;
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
			if (targetCapacity > controls.get_capacity())
				controls.grow(targetCapacity);

			typename Base::Tracked newStates(wordCapacity);
			newStates.zero();
			Controls newControls(targetCapacity);
			newControls.fill(empty_control);
			T* const newData = ALLOCATOR::allocate(targetCapacity);
			T* const oldData = Base::get_data();

			try {
				for (const INDEX oldIndex : Base::tracked.ones()) {
					if (oldIndex >= oldCapacity)
						continue;
					T& key = oldData[oldIndex];
					const uint64_t hash = Algorithms::hash(key);
					const auto start = static_cast<INDEX>(hash % targetCapacity);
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
			controls.fill(empty_control);
			std::copy_n(newControls.get_data(), targetCapacity, controls.get_data());
			ALLOCATOR::deallocate(oldData);
			Base::set_capacity(targetCapacity);
			Base::set_data(newData);
		}

	public:

#pragma region Constructors

		using Base::Base;

		constexpr SwissHashmap() : Base(), controls() {}

		constexpr explicit SwissHashmap(const INDEX initialCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
			: Base(initialCapacity), controls(initialCapacity)
		{
			controls.zero();
		}

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr INDEX find_occupied(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();

			assert(capacity > 0, "'capacity'<=0");

			const uint64_t hash = Algorithms::hash(key);
			const auto start = static_cast<INDEX>(hash % capacity);
			const uint8_t keyFingerprint = fingerprint(hash);
			const T* const data = Base::get_data();

			for (INDEX group = 0; group < capacity; group += group_width) {
				const INDEX groupSize = capacity - group < group_width ? capacity - group : group_width;
				for (INDEX lane = 0; lane < groupSize; ++lane) {
					const INDEX index = wrap(start, group + lane, capacity);
					const uint8_t control = controls.get(index);
					if (control == empty_control)
						return invalid_index;
					if (control == keyFingerprint && Base::tracked.get_bit_at(index) && key == data[index])
						return index;
				}
			}

			return invalid_index;
		}

		[[nodiscard]] constexpr INDEX find_unoccupied(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();

			assert(capacity > 0, "'capacity'<=0");

			const auto start = static_cast<INDEX>(Algorithms::hash(key) % capacity);
			INDEX firstDeleted = capacity;
			for (INDEX distance = 0; distance < capacity; ++distance) {
				const INDEX index = wrap(start, distance, capacity);
				if (const uint8_t control = controls.get(index); control == deleted_control && firstDeleted == capacity)
					firstDeleted = index;
				else if (control == empty_control)
					return firstDeleted == capacity ? index : firstDeleted;
			}

			return firstDeleted;
		}

		constexpr INDEX insert(const T& key)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			const INDEX capacity = Base::get_capacity();

			assert(capacity > 0, "'capacity'<=0");

			const INDEX index = find_unoccupied(key);
			if (index == capacity)
				return invalid_index;

			insert_at(key, index);

			return index;
		}

		constexpr INDEX insert(T&& key)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			const INDEX capacity = Base::get_capacity();

			assert(capacity > 0, "'capacity'<=0");

			const INDEX index = find_unoccupied(key);
			if (index == capacity)
				return invalid_index;

			insert_at(key, index);

			return index;
		}

		[[nodiscard]] constexpr bool can_insert_at(const INDEX index) const noexcept {
			return !Base::is_tracking(index);
		}

		constexpr void insert_at(const T& key, const INDEX index)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			assert(Base::is_valid_index(index), "Base::is_invalid_index(index)==true");

			copy_construct_at(Base::get_data() + index, key);
			controls.get(index) = fingerprint(Algorithms::hash(key));
			Base::tracked.set_bit_at(index);
			Base::set_size(Base::get_size() + 1);
		}

		constexpr void insert_at(T&& key, const INDEX index)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			assert(Base::is_valid_index(index), "Base::is_invalid_index(index)==true");

			move_construct_at(Base::get_data() + index, key);
			controls.get(index) = fingerprint(Algorithms::hash(key));
			Base::tracked.set_bit_at(index);
			Base::set_size(Base::get_size() + 1);
		}

		[[nodiscard]] constexpr bool can_remove_at(const INDEX index) const noexcept {
			return Base::is_tracking(index);
		}

		constexpr void remove(const T& key) noexcept {
			remove_at(find_occupied(key));
		}

		constexpr void remove_at(const INDEX index) noexcept {
			const INDEX capacity = Base::get_capacity();

			assert(Base::is_valid_index(index), "Base::is_invalid_index(index)==true");

			if constexpr (!std::is_trivially_destructible_v<T>)
				destroy_at(Base::get_data() + index);
			controls.get(index) = deleted_control;
			Base::untrack(index);
			Base::set_size(Base::get_size() - 1);
		}

		constexpr INDEX upsert(const T& key) {
			const INDEX index = find_occupied(key);
			return index == Base::get_capacity() ? insert(key) : index;
		}

		constexpr INDEX upsert(T&& key) {
			const INDEX index = find_occupied(key);
			return index == Base::get_capacity() ? insert(std::move(key)) : index;
		}

#pragma region Memory Management

		constexpr void double_capacity()
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			grow(capacity << 1);
		}

		constexpr void empty() noexcept {
			Base::empty();
			controls.fill(empty_control);
		}

		[[nodiscard]] constexpr bool should_grow() const noexcept {
			return static_cast<double>(Base::get_size()) / Base::get_capacity() > 0.8;
		}

		constexpr void grow(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			helper_resize(newCapacity);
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
			if (newCapacity >= Base::get_capacity())
				grow(newCapacity);
			else
				shrink(newCapacity);
		}

		constexpr void shrink(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			helper_resize(newCapacity);
		}

		constexpr void shrink_to_fit()
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			resize(Base::get_size());
		}

#pragma endregion

#pragma endregion

	};
}