#pragma once

#include "Arenas/TrackedContainer.hpp"
#include "General/KeyValuePair.hpp"
#include "Memory/hash.hpp"

namespace DSA { // TODO

	/// @brief A policy defining the strategy behind removing elements.
	enum class RemovalPolicy {

		/// @brief Removal is disabled.
		NONE,

		/// @details Indices are not stable.
		SHIFT,

		/// @details Indices are stable, but extra space is used.
		TOMBSTONE

	};

	/**
	 * @brief Hashmap using linear probing and tracked storage.
	 *
	 * @tparam CONTAINER_POLICY Storage configuration.
	 * @tparam KEY Key type.
	 * @tparam VALUE Mapped value type.
	 * @tparam REMOVAL_POLICY Determines whether and how elements can be removed.
	 *
	 * @note Removal is disabled by default.
	 * @note Removal strategies may affect the indices of existing elements.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, typename KEY, typename VALUE = void, RemovalPolicy REMOVAL_POLICY = RemovalPolicy::SHIFT>
		requires std::is_nothrow_destructible_v<KeyValuePair<KEY, VALUE>>
	class Hashmap : public TrackedContainer<CONTAINER_POLICY, KeyValuePair<KEY, VALUE>> {
	public:

#pragma region Definitions

		using Base = TrackedContainer<CONTAINER_POLICY, KeyValuePair<KEY, VALUE>>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;
		using typename Base::TrackedBitset;

		constexpr static bool is_dynamic = Base::is_dynamic;
		constexpr static bool is_nothrow_relocatable = noexcept(Algorithms::hash(std::declval<const T&>())) &&
			(std::is_nothrow_move_constructible_v<T> || std::is_nothrow_copy_constructible_v<T>);
		constexpr static bool is_nothrow_equal = requires(const KEY& left, const KEY& right) {
			{ left == right } noexcept -> std::convertible_to<bool>;
		};
		constexpr static bool is_nothrow_not_equal = requires(const KEY& left, const KEY& right) {
			{ left != right } noexcept -> std::convertible_to<bool>;
		};
		constexpr static INDEX invalid_index = Base::invalid_index;

		using TombstoneBitset = conditionally_empty_t<REMOVAL_POLICY != RemovalPolicy::TOMBSTONE, TrackedBitset>;

#pragma endregion

	protected:

#pragma region Properties

		[[no_unique_address]] TombstoneBitset tombstones;

#pragma endregion

#pragma region Methods

		template <ResizeOperation RESIZE_OPERATION>
			requires (RESIZE_OPERATION == ResizeOperation::GROW || RESIZE_OPERATION == ResizeOperation::SHRINK)
		constexpr void helper_resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base> && is_nothrow_relocatable
				&& noexcept(TrackedBitset(Base::get_bitset_capacity(newCapacity))))
		    requires is_dynamic
		{
			require(Base::get_capacity() != newCapacity);
			if constexpr (RESIZE_OPERATION == ResizeOperation::GROW)
				require(Base::get_capacity() < newCapacity);
			else
				require(Base::get_capacity() > newCapacity);

			const INDEX capacity = Base::get_capacity();
			T* const oldData = Base::get_data();

			T* const newData = ALLOCATOR::allocate(newCapacity);

			TrackedBitset newTracked; //! Maybe combine tracked and tombstone bitsets
			if constexpr (std::is_nothrow_constructible_v<TrackedBitset, INDEX>)
				newTracked = TrackedBitset(Base::get_bitset_capacity(newCapacity));
			else {
				try {
					newTracked = TrackedBitset(Base::get_bitset_capacity(newCapacity));
				}
				catch (...) {
					ALLOCATOR::deallocate(newData);
					throw;
				}
			}
			newTracked.zero();

			const auto find_destination = [&](const T& key) constexpr {
				INDEX index = Algorithms::hash(key) % newCapacity;
				while (newTracked.get_bit_at(index))
					index = index + 1 == newCapacity ? 0 : index + 1;

				return index;
			};

			const auto cleanup_new = [&]() constexpr noexcept {
				if constexpr (!std::is_trivially_destructible_v<T>)
					for (const INDEX index : newTracked.ones())
						destroy_at(newData + index);

				ALLOCATOR::deallocate(newData);
			};

			const auto relocate = [&]() constexpr {
				for (const INDEX oldIndex : Base::tracked.ones()) {
					if (oldIndex >= capacity)
						continue;

					T& key = oldData[oldIndex];
					const INDEX newIndex = find_destination(key);

					if constexpr (std::is_nothrow_move_constructible_v<T> || !std::is_copy_constructible_v<T>)
						move_construct_at(newData + newIndex, key);
					else
						copy_construct_at(newData + newIndex, key);

					newTracked.set_bit_at(newIndex);
				}
			};

			if constexpr (is_nothrow_relocatable)
				relocate();
			else {
				try {
					relocate();
				}
				catch (...) {
					cleanup_new();
					throw;
				}
			}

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

		[[nodiscard]] constexpr bool contains(const KEY& key) const noexcept (noexcept(find(key))) {
			return Base::is_valid_index(find(key));
		}

#pragma endregion

#pragma region Find, Find Occupied, Find Unoccupied, Insert, Upsert

		/// @brief Find a key which is NOT guaranteed to have been inserted.
		/// @pre this->get_capacity() > 0
		/// @pre this->has_data()
		/// @see find_occupied
		/// @see find_unoccupied
		[[nodiscard]] constexpr INDEX find(const KEY& key) const noexcept (noexcept(Algorithms::hash(key)) && is_nothrow_equal) {
			require(Base::get_capacity() > 0);
			require(Base::has_data());
			const T* const data = Base::get_data();
			const INDEX begin = Algorithms::hash(key) % Base::get_capacity();

			// TODO:TEST standard is_tracking(index) && key == data[index] loop against the following for performance.

			INDEX end = Base::find_first_untracked_at_or_after(begin);

			if (begin == end)
				return invalid_index;
			for (INDEX index = begin; index < end; ++index)
				if (key == data[index].key)
					return index;

			end = Base::find_first_untracked();
			if (end > begin)
				end = begin;

			for (INDEX index = 0; index < end; ++index)
				if (key == data[index].key)
					return index;

			return invalid_index;
		}

		/// @brief Find a key which is guaranteed to have been inserted.
		/// @pre this->get_capacity() > 0
		/// @pre this->has_data()
		/// @see find
		/// @see find_unoccupied
		[[nodiscard]] constexpr INDEX find_occupied(const KEY& key) const
			noexcept (noexcept(find(key)) && is_nothrow_not_equal)
		{
			require(Base::get_capacity() > 0);
			require(Base::has_data());
			const INDEX capacity = Base::get_capacity();
			require(Base::is_valid_index(find(key)));
			const T* const data = Base::get_data();
			const INDEX begin = Algorithms::hash(key) % capacity;

			INDEX index = begin;
			while (key != data[index].key)
				index = index + 1 == capacity ? 0 : index + 1;

			return index;
		}

		/// @brief Find a key which is guaranteed to NOT have been inserted.
		/// @pre this->get_capacity() > 0
		/// @see find
		/// @see find_occupied
		[[nodiscard]] constexpr INDEX find_unoccupied(const KEY& key) const noexcept (noexcept(Algorithms::hash(key))) {
			require(Base::get_capacity() > 0);
			require(Base::has_data());
			const INDEX capacity = Base::get_capacity();
			const INDEX begin = Algorithms::hash(key) % capacity;

			INDEX index = Base::find_first_untracked_at_or_after(begin);
			if (index < capacity)
				return index;

			index = Base::find_first_untracked();
			return index < begin && index < capacity ? index : invalid_index;
		}

		/// @param key The key that could be inserted
		/// @see insert
		[[nodiscard]] constexpr bool can_insert(const KEY& key) const noexcept (noexcept(contains(key))) {
			return !contains(key);
		}

		/// @brief Insert a key.
		/// @details Use upsert instead if you're unsure if the key already exists in this map.
		/// @see can_insert
		/// @see upsert
		constexpr INDEX insert(const T& key)
			noexcept (noexcept(find_unoccupied(key.key)) && noexcept(insert_at(key, INDEX{})))
		{
			const INDEX index = find_unoccupied(key.key);
			if (Base::is_valid_index(index))
				insert_at(key, index);
			return index;
		}

		/// @brief Insert a key.
		/// @details Use upsert instead if you're unsure if the key already exists in this map.
		/// @see can_insert
		/// @see upsert
		constexpr INDEX insert(T&& key)
			noexcept (noexcept(find_unoccupied(key.key)) && noexcept(insert_at(std::move(key), INDEX{})))
		{
			const INDEX index = find_unoccupied(key.key);
			if (Base::is_valid_index(index))
				insert_at(std::forward<T>(key), index);
			return index;
		}

		/// @brief Inserts a key-only entry.
		constexpr INDEX insert(const KEY& key)
			noexcept (noexcept(find_unoccupied(key)) && noexcept(insert_at(T(key), INDEX{})))
			requires std::is_void_v<VALUE>
		{
			const INDEX index = find_unoccupied(key);
			if (Base::is_valid_index(index))
				insert_at(T(key), index);
			return index;
		}

		/// @brief Inserts a key-only entry by move.
		constexpr INDEX insert(KEY&& key)
			noexcept (noexcept(find_unoccupied(key)) && noexcept(insert_at(T(std::move(key)), INDEX{})))
			requires std::is_void_v<VALUE>
		{
			const INDEX index = find_unoccupied(key);
			if (Base::is_valid_index(index))
				insert_at(T(std::move(key)), index);
			return index;
		}

		/// @brief Inserts a key and mapped value.
		template <typename VALUE_ = VALUE>
		constexpr INDEX insert(const KEY& key, const VALUE_& value)
			noexcept (noexcept(insert(T(key, value))))
			requires (!std::is_void_v<VALUE_> && std::same_as<VALUE_, VALUE>)
		{
			return insert(T(key, value));
		}

		/// @brief Inserts a key and mapped value by move.
		template <typename VALUE_ = VALUE>
		constexpr INDEX insert(KEY&& key, VALUE_&& value)
			noexcept (noexcept(insert(T(std::move(key), std::forward<VALUE_>(value)))))
			requires (!std::is_void_v<VALUE_> && std::same_as<VALUE_, VALUE>)
		{
			return insert(T(std::move(key), std::forward<VALUE_>(value)));
		}

		/// @param index The index at which a key could be inserted
		/// @pre this->is_valid_index(@p index)
		/// @see insert_at
		[[nodiscard]] constexpr bool can_insert_at(const INDEX index) const noexcept {
			require(Base::is_valid_index(index));
			return !Base::is_tracking(index);
		}

		/// @brief Insert the @p keyValuePair at the @p index.
		/// @param keyValuePair The key to insert
		/// @param index The index at which to insert the key
		/// @pre this->has_data()
		/// @pre this->can_insert_at(@p index)
		/// @see can_insert_at
		constexpr void insert_at(const T& keyValuePair, const INDEX index)
		noexcept (std::is_nothrow_copy_constructible_v<T>) {
			require(Base::has_data());
			require(can_insert_at(index));
			copy_construct_at(Base::get_data() + index, keyValuePair);
			Base::track(index);
			if constexpr (REMOVAL_POLICY == RemovalPolicy::TOMBSTONE)
				tombstones.reset_bit_at(index);
			Base::set_size(Base::get_size() + 1);
		}

		/// @brief Insert the @p keyValuePair at the @p index.
		/// @param keyValuePair The KeyValuePair to insert
		/// @param index The index at which to insert the key
		/// @pre this->has_data()
		/// @pre this->can_insert_at(@p index)
		/// @see can_insert_at
		constexpr void insert_at(T&& keyValuePair, const INDEX index)
		noexcept (std::is_nothrow_move_constructible_v<T>) {
			require(Base::has_data());
			require(can_insert_at(index));
			move_construct_at(Base::get_data() + index, keyValuePair);
			Base::track(index);
			Base::set_size(Base::get_size() + 1);
		}

		/// @brief Insert a KeyValuePair if the key isn't already inserted.  Otherwise, update the value.
		/// @param key The key to upsert
		/// @param value The value to upsert
		/// @pre (PRECONDITIONS OF this->insert_at(@p key, this->find(@p key))) || !this->contains(@p key)
		/// @see insert
		template <typename VALUE_ = VALUE>
		constexpr INDEX upsert(const KEY& key, const VALUE_& value)
		noexcept (std::is_nothrow_copy_assignable_v<VALUE> && std::is_nothrow_copy_constructible_v<T>
			&& noexcept(Algorithms::hash(key)) && noexcept(find(key)))
		requires (!std::is_void_v<VALUE_> && std::same_as<VALUE_, VALUE>) {
			const INDEX index = find(key);
			if (Base::is_invalid_index(index)) // construct
				return insert(key, value);
			if constexpr (std::is_copy_assignable_v<VALUE>) // assign
				Base::get(index).value = value;

			return index;
		}

		/// @brief Insert a KeyValuePair if the key isn't already inserted.  Otherwise, update the value.
		/// @param keyValuePair The KeyValuePair to upsert
		/// @pre (PRECONDITIONS OF this->insert_at(keyValuePair.key, this->find(@p keyValuePair.key))) || !this->contains(@p keyValuePair.key)
		/// @see insert
		constexpr INDEX upsert(const T& keyValuePair)
		noexcept (noexcept(upsert(keyValuePair.key, keyValuePair.value)))
		requires (!std::is_void_v<VALUE>) {
			return upsert(keyValuePair.key, keyValuePair.value);
		}

		/// @brief Insert a KeyValuePair if the key isn't already inserted.  Otherwise, update the value.
		/// @param key The key to upsert
		/// @param value The value to upsert
		/// @pre (PRECONDITIONS OF this->insert_at(@p key, this->find(@p key))) || !this->contains(@p key)
		/// @see insert
		template <typename VALUE_ = VALUE>
		constexpr INDEX upsert(KEY&& key, VALUE_&& value)
		noexcept (std::is_nothrow_move_assignable_v<VALUE> && std::is_nothrow_move_constructible_v<T>
			&& noexcept(Algorithms::hash(key)) && noexcept(find(key)))
		requires (!std::is_void_v<VALUE_> && std::same_as<VALUE_, VALUE>) {
			const INDEX index = find(key);
			if (Base::is_invalid_index(index)) // construct
				return insert(std::move(key), std::forward<VALUE_>(value));
			if constexpr (std::is_move_assignable_v<VALUE>) // assign
				Base::get(index).value = std::forward<VALUE_>(value);

			return index;
		}

		/// @brief Insert a KeyValuePair if the key isn't already inserted.  Otherwise, update the value.
		/// @param keyValuePair The KeyValuePair to upsert
		/// @pre (PRECONDITIONS OF this->insert_at(keyValuePair.key, this->find(@p keyValuePair.key))) || !this->contains(keyValuePair.key)
		/// @see insert
		constexpr INDEX upsert(T&& keyValuePair)
		noexcept (noexcept(upsert(std::move(keyValuePair.key), std::move(keyValuePair.value))))
		requires (!std::is_void_v<VALUE>) {
			return upsert(std::move(keyValuePair.key), std::move(keyValuePair.value));
		}

		/// @brief Returns the existing index for @p key or inserts it when absent.
		constexpr INDEX upsert(const KEY& key)
			noexcept (noexcept(find(key)) && noexcept(insert(key)))
			requires std::is_void_v<VALUE>
		{
			const INDEX index = find(key);
			return Base::is_valid_index(index) ? index : insert(key);
		}

		/// @brief Returns the existing index for @p key or moves it into a new entry.
		constexpr INDEX upsert(KEY&& key)
			noexcept (noexcept(find(key)) && noexcept(insert(std::move(key))))
			requires std::is_void_v<VALUE>
		{
			const INDEX index = find(key);
			return Base::is_valid_index(index) ? index : insert(std::move(key));
		}

		[[nodiscard]] constexpr bool can_remove_at(const INDEX index) const noexcept {
			require(Base::is_valid_index(index));
			return Base::is_tracking(index);
		}

		constexpr void remove(const KEY& key) noexcept (noexcept(find_occupied(key)) && noexcept(remove_at(INDEX{})))
		requires (REMOVAL_POLICY != RemovalPolicy::NONE) {
			remove_at(find_occupied(key));
		}

		constexpr void remove_at(const INDEX index)
			noexcept (noexcept(Algorithms::hash(std::declval<const T&>()))
				&& (REMOVAL_POLICY != RemovalPolicy::SHIFT || std::is_nothrow_move_constructible_v<T>))
		requires (REMOVAL_POLICY != RemovalPolicy::NONE) {
			require(can_remove_at(index));
			const INDEX capacity = Base::get_capacity();
			T* const data = Base::get_data();

			if constexpr (!std::is_trivially_destructible_v<T>)
				destroy_at(data + index);
			Base::untrack(index);

			if constexpr (REMOVAL_POLICY == RemovalPolicy::SHIFT) {
				INDEX hole = index;
				INDEX current = hole + 1 == capacity ? 0 : hole + 1;
				while (Base::is_tracking(current)) {
					const INDEX home = Algorithms::hash(data[current]) % capacity;
					const INDEX holeDistance = hole >= home ? hole - home : capacity - home + hole;
					const INDEX currentDistance = current >= home ? current - home : capacity - home + current;
					if (holeDistance < currentDistance) {
						move_construct_at(data + hole, data[current]);
						destroy_at(data + current);

						Base::untrack(current);
						Base::track(hole);

						hole = current;
					}

					current = current + 1 == capacity ? 0 : current + 1;
				}
			}
			else if constexpr (REMOVAL_POLICY == RemovalPolicy::TOMBSTONE)
				tombstones.set_bit_at(index);

			Base::set_size(Base::get_size() - 1);
		}

#pragma endregion

#pragma region Memory Management

		constexpr void double_capacity()
			noexcept (concepts::NothrowResizableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Base::get_capacity() << 1);
		}

		constexpr void expand(const float ratio = 1.5)
			noexcept (concepts::NothrowResizableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Math::ceiling(Base::get_capacity() * ratio));
		}

		[[nodiscard]] constexpr bool should_grow() const noexcept {
			require(Base::get_capacity() > 0);
			return static_cast<double>(Base::get_size()) / Base::get_capacity() > 0.8;
		}

		constexpr void grow(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			if (newCapacity > Base::get_capacity())
				helper_resize<ResizeOperation::GROW>(newCapacity);
		}

		constexpr void reserve(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			if (newCapacity > Base::get_capacity())
				grow(newCapacity);
		}

		constexpr void resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			if (newCapacity > capacity)
				grow(newCapacity);
			else if (newCapacity < capacity)
				shrink(newCapacity);
		}

		constexpr void shrink(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			if (newCapacity < Base::get_capacity())
				helper_resize<ResizeOperation::SHRINK>(newCapacity);
		}

		constexpr void shrink_to_fit()
			noexcept (concepts::NothrowResizableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			const INDEX size = Base::get_size();
			shrink(size == 0 ? INDEX{ 1 } : size);
		}

#pragma endregion

#pragma region Testing

		[[nodiscard]] static bool run_tests()
			requires (is_dynamic && std::is_void_v<VALUE>
				&& requires { KEY{ 1 }; { KEY{ 1 } == KEY{ 1 } } -> std::convertible_to<bool>; })
		{
			Hashmap map(8);
			const INDEX first = map.insert(KEY{ 1 });
			const INDEX collision = map.insert(KEY{ 9 });
			if (first == invalid_index || collision == invalid_index || first == collision
				|| !map.contains(KEY{ 1 }) || map.find_occupied(KEY{ 9 }) != collision
				|| !map.can_insert(KEY{ 17 }) || map.should_grow())
				return false;

			if (map.upsert(KEY{ 1 }) != first || map.get_size() != 2)
				return false;
			map.grow(16);
			if (map.get_capacity() != 16 || !map.contains(KEY{ 1 }) || !map.contains(KEY{ 9 }))
				return false;

			map.remove(KEY{ 1 });
			if (map.contains(KEY{ 1 }) || !map.contains(KEY{ 9 }) || map.get_size() != 1)
				return false;
			map.resize(4);
			if (map.get_capacity() != 4 || !map.contains(KEY{ 9 }))
				return false;
			map.empty();
			return map.get_size() == 0 && !map.contains(KEY{ 9 });
		}

		[[nodiscard]] static bool run_tests()
			requires (is_dynamic && !std::is_void_v<VALUE>
				&& requires { KEY{ 1 }; VALUE{ 1 }; { VALUE{ 1 } == VALUE{ 1 } } -> std::convertible_to<bool>; })
		{
			Hashmap map(8);
			const INDEX index = map.insert(KEY{ 1 }, VALUE{ 10 });
			if (index == invalid_index || map.get(index).value != VALUE{ 10 })
				return false;
			if (map.upsert(KEY{ 1 }, VALUE{ 12 }) != index || map.get(index).value != VALUE{ 12 })
				return false;
			map.insert(KEY{ 2 }, VALUE{ 20 });
			map.grow(16);
			if (map.get_capacity() != 16 || map.find_occupied(KEY{ 2 }) == invalid_index
				|| map.get(map.find_occupied(KEY{ 1 })).value != VALUE{ 12 })
				return false;
			map.remove(KEY{ 1 });
			if (map.contains(KEY{ 1 }) || map.get_size() != 1)
				return false;
			map.empty();
			return map.get_size() == 0;
		}

#pragma endregion

#pragma endregion

	};

}
