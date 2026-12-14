#pragma once

#include "../../Algorithms/Memory/hash.hpp"
#include "../Arenas/TrackedContainer.hpp"

namespace DSA {

	template <concepts::ContainerPolicy ContainerPolicy, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class Hashmap : public TrackedContainer<ContainerPolicy, T_> {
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

#pragma region Methods

		template <ResizeOperation RESIZE_OPERATION>
			requires (RESIZE_OPERATION != ResizeOperation::UNKNOWN)
		constexpr void helper_resize(const INDEX newCapacity)
		    noexcept(
		        concepts::NothrowResizableStorage<Base>
		        && noexcept(Algorithms::hash(std::declval<const T&>()))
		        && std::is_nothrow_constructible_v<typename Base::TRACKED, INDEX>
		        && std::is_nothrow_move_assignable_v<typename Base::TRACKED>
		    )
		    requires is_dynamic
		{
			if constexpr (RESIZE_OPERATION == ResizeOperation::GROW)
				assert(newCapacity > oldCapacity, "GROW:'newCapacity'<='oldCapacity'");
			else
				assert(newCapacity < oldCapacity, "SHRINK:'newCapacity'>='oldCapacity'");
			assert(newCapacity != 0, "'newCapacity'==0");
			assert(newCapacity >= size, "'newCapacity'<'size'");

		    using TRACKED = Base::TRACKED;

			const INDEX oldCapacity = Base::get_capacity();
		    T* const oldData = Base::get_data();
		    const INDEX size = Base::get_size();

		    // Ceiling division without overflowing newCapacity + BIT_COUNT - 1.
		    const INDEX newBitsetCapacity = Base::get_bitset_capacity(newCapacity);

		    TRACKED newTracked(newBitsetCapacity);
		    newTracked.zero();

		    T* const newData = ALLOCATOR::allocate(newCapacity);

		    // Finds an available slot using linear probing.
		    const auto find_destination = [&](const T& key) constexpr noexcept {
		        INDEX index = Algorithms::hash(key) % newCapacity;
		        while (newTracked.get_bit_at(index))
		            index = index + 1 == newCapacity ? 0 : index + 1;
		        return index;
		    };

		    // Tracks successfully relocated elements.
		    const auto cleanup_new = [&]() constexpr noexcept {
		        if constexpr (!std::is_trivially_destructible_v<T>)
		            for (const INDEX index : newTracked.ones())
		                destroy_at(newData + index);

		        ALLOCATOR::deallocate(newData);
		    };

		    // Relocation.
		    if constexpr (concepts::NothrowResizableStorage<Base> && noexcept(Algorithms::hash(std::declval<const T&>()))) {
		        for (const INDEX oldIndex : Base::tracked.ones()) {
		            T& key = oldData[oldIndex];
		            const INDEX newIndex = find_destination(key);
		            move_construct_at(newData + newIndex, key);
		            newTracked.set_bit_at(newIndex);
		        }
		    }
		    else if constexpr (std::is_copy_constructible_v<T>) {
		        // Copy fallback: preserves the original elements on failure.
		        try {
		            for (const INDEX oldIndex : Base::tracked.ones()) {
		                const T& key = oldData[oldIndex];
		                const INDEX newIndex = find_destination(key);
		                copy_construct_at(newData + newIndex, key);
		                newTracked.set_bit_at(newIndex);
		            }
		        }
		        catch (...) {
		            cleanup_new();
		            throw;
		        }
		    }
		    else {
		        // Move-only, potentially throwing fallback.
		        try {
		            for (const INDEX oldIndex : Base::tracked.ones()) {
		                T& key = oldData[oldIndex];
		                const INDEX newIndex = find_destination(key);
		                move_construct_at(newData + newIndex, key);
		                newTracked.set_bit_at(newIndex);
		            }
		        }
		        catch (...) {
		            cleanup_new();
		            throw;
		        }
		    }

		    // Commit.
		    // No potentially throwing operations should occur beyond this point.

		    if constexpr (!std::is_trivially_destructible_v<T>)
		        for (const INDEX oldIndex : Base::tracked.ones())
		        	destroy_at(oldData + oldIndex);

		    Base::tracked = std::move(newTracked);

		    Base::set_capacity(newCapacity);
		    Base::set_data(newData);

		    ALLOCATOR::deallocate(oldData);
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		using Base::Base;

#pragma endregion

#pragma region Methods

#pragma region Checks

		[[nodiscard]] constexpr bool contains(const T& key) const noexcept {
			return find_occupied(key) != Base::get_capacity(); // TODO: create invalid_index policy
		}

#pragma endregion

#pragma region Find, Find Occupied, Find Unoccupied, Insert, Upsert

		[[nodiscard]] constexpr INDEX find(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();
			const T* const data = Base::get_data();
			const INDEX begin = Algorithms::hash(key) % capacity;

			INDEX end = Base::find_first_untracked_at_or_after(begin);
			for (INDEX index = begin; index < end; ++index)
				if (key == data[index])
					return index;

			if (end == capacity) {
				end = Base::find_first_untracked_before(begin);
				for (INDEX index = 0; index < end; ++index)
					if (key == data[index])
						return index;
			}

			return invalid_index;
		}

		[[nodiscard]] constexpr INDEX find_occupied(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();
			const T* const data = Base::get_data();
			const INDEX begin = Algorithms::hash(key) % capacity;

			INDEX index = begin;
			for (; index < capacity; ++index)
				if (key == data[index])
					return index;

			for (index = 0; index < begin; ++index)
				if (key == data[index])
					return index;

			return invalid_index;
		}

		[[nodiscard]] constexpr INDEX find_unoccupied(const T& key) const noexcept {
			const INDEX capacity = Base::get_capacity();
			const INDEX begin = Algorithms::hash(key) % capacity;

			INDEX index = Base::find_first_untracked_at_or_after(begin);
			if (index == capacity)
				index = Base::find_first_untracked_before(begin);
			//if (index == capacity) // if container is used well, unreachable due to threshold in DynamicContainer
			//    return capacity;

			return index;
		}

		[[nodiscard]] constexpr bool can_insert(const T& key) const noexcept {
			return !contains(key);
		}

		/// @details Use @ref upsert instead if you're unsure if the key already exists in this map.
		/// @see upsert(const T&)
		constexpr INDEX insert(const T& key)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			const INDEX capacity = Base::get_capacity();
			return insert_at(key, find_unoccupied(key));
		}

		/// @details Use @ref upsert instead if you're unsure if the key already exists in this map.
		/// @see upsert(T&&)
		constexpr INDEX insert(T&& key)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			const INDEX capacity = Base::get_capacity();
			return insert_at(std::forward<T>(key), find_unoccupied(key));
		}

		[[nodiscard]] constexpr bool can_insert_at(const INDEX index) const noexcept {
			return !Base::is_tracking(index);
		}

		constexpr void insert_at(const T& key, const INDEX index)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			copy_construct_at(Base::get_data() + index, key);
			Base::track(index);
			Base::set_size(Base::get_size() + 1);
		}

		constexpr void insert_at(T&& key, const INDEX index)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			move_construct_at(Base::get_data() + index, key);
			Base::track(index);
			Base::set_size(Base::get_size() + 1);
		}

		constexpr INDEX upsert(const T& key)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			const INDEX capacity = Base::get_capacity();
			const INDEX index = find_occupied(key);
			if (index == capacity)
				return insert(key);
			return index;
		}

		constexpr INDEX upsert(T&& key)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			const INDEX capacity = Base::get_capacity();
			const INDEX index = find_occupied(key);
			if (index == capacity)
				return insert(std::forward<T>(key));
			return index;
		}

		/* TODO?
		constexpr bool can_remove_at() const noexcept {
			return false;
		}

		constexpr void remove(const T& key) noexcept {
			remove_at(find_occupied(key));
		}

		constexpr void remove_at(const INDEX index) noexcept {
			if constexpr (!std::is_trivially_destructible_v<T>)
				destroy_at(Base::get_data() + index);
			Base::untrack(index);
			Base::set_size(Base::get_size() - 1);
		}
		*/

#pragma endregion

#pragma region Memory Management

		constexpr void double_capacity()
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			grow(capacity << 1);
		}

		constexpr void expand(const float ratio = 1.5)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			grow(Math::ceiling(capacity * ratio));
		}

		[[nodiscard]] constexpr bool should_grow() const noexcept {
			const INDEX capacity = Base::get_capacity();
			return static_cast<double>(Base::get_size()) / capacity > 0.8;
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
			const INDEX capacity = Base::get_capacity();
			if (newCapacity > capacity)
				grow(newCapacity);
		}

		constexpr void resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			if (newCapacity >= capacity)
				grow(newCapacity);
			else
				shrink(newCapacity);
		}

		constexpr void shrink(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			helper_resize<ResizeOperation::SHRINK>(newCapacity);
		}

		constexpr void shrink_to_fit()
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			shrink(Base::get_size());
		}

#pragma endregion

#pragma endregion

	};

}
