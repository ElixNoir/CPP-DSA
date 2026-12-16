#pragma once

#include "../../Algorithms/Memory/hash.hpp"
#include "../Arenas/TrackedContainer.hpp"

#include <algorithm>
#include <cstdint>
#include <type_traits>

namespace DSA {

	/**
	 * @brief A Swiss-table-style open-addressed map with byte control fingerprints.
	 *
	 * @tparam CONTAINER_POLICY Storage policy for keys, tracking bits, and controls.
	 * @tparam T_ Key type; its destructor must not throw.
	 */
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

		constexpr static bool is_nothrow_relocatable = noexcept(Algorithms::hash(std::declval<const T&>())) &&
			(std::is_nothrow_move_constructible_v<T> || std::is_nothrow_copy_constructible_v<T>);
		constexpr static bool is_nothrow_equal = requires(const T& left, const T& right) {
			{ left == right } noexcept -> std::convertible_to<bool>;
		};

		constexpr static INDEX group_width = 16;
		constexpr static uint8_t empty_control = 0x80;
		constexpr static uint8_t deleted_control = 0xFE;

#pragma endregion

	protected:

#pragma region Properties

		Controls controls;

#pragma endregion

		constexpr static INDEX wrap(const INDEX start, const INDEX offset, const INDEX capacity) noexcept {
			const INDEX remaining = capacity - start;
			return offset >= remaining ? offset - remaining : start + offset;
		}

		constexpr static uint8_t fingerprint(const uint64_t hash) noexcept {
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

		template <ResizeOperation RESIZE_OPERATION>
			requires (RESIZE_OPERATION == ResizeOperation::GROW || RESIZE_OPERATION == ResizeOperation::SHRINK)
		constexpr void helper_resize(const INDEX newCapacity)
			noexcept(concepts::NothrowResizableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			const INDEX oldCapacity = Base::get_capacity();
			[[maybe_unused]] const INDEX size = Base::get_size();
			const INDEX capacity = newCapacity < size ? size : newCapacity;
			const INDEX targetCapacity = capacity == 0 ? 1 : capacity;
			if (newCapacity == oldCapacity)
				return;

			require(targetCapacity >= size);
			if constexpr (RESIZE_OPERATION == ResizeOperation::GROW)
				require(newCapacity > oldCapacity);
			else
				require(newCapacity < oldCapacity);

			const INDEX wordCapacity = Base::get_bitset_capacity(targetCapacity);
			if (wordCapacity > Base::tracked.get_capacity())
				Base::tracked.grow(wordCapacity);
			if (targetCapacity > controls.get_capacity())
				controls.grow(targetCapacity);

			typename Base::Tracked newStates(wordCapacity);
			newStates.zero();
			Controls newControls(targetCapacity);
			newControls.fill_construct(empty_control, targetCapacity);
			T* const newData = ALLOCATOR::allocate(targetCapacity);
			T* const oldData = Base::get_data();

			const auto relocate = [&]() constexpr {
				for (const INDEX oldIndex : Base::tracked.ones()) {
					if (oldIndex >= oldCapacity)
						continue;
					T& key = oldData[oldIndex];
					const uint64_t hash = Algorithms::hash(key);
					const auto start = static_cast<INDEX>(hash % targetCapacity);
					const INDEX newIndex = find_rehash_slot(newControls.get_data(), targetCapacity, start);
					construct_relocated(newData + newIndex, key);
					newStates.set_bit_at(newIndex);
					newControls.get(newIndex) = fingerprint(hash);
				}
			};
			const auto cleanup_new = [&]() constexpr noexcept {
				if constexpr (!std::is_trivially_destructible_v<T>)
					for (const INDEX index : newStates.ones())
						destroy_at(newData + index);
				ALLOCATOR::deallocate(newData);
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

			if constexpr (!std::is_trivially_destructible_v<T>) {
				for (const INDEX index : Base::tracked.ones())
					if (index < oldCapacity)
						destroy_at(oldData + index);
			}
			Base::tracked.zero();
			for (const INDEX index : newStates.ones())
				Base::tracked.set_bit_at(index);
			controls.fill_construct(empty_control, controls.get_capacity());
			std::copy_n(newControls.get_data(), targetCapacity, controls.get_data());
			ALLOCATOR::deallocate(oldData);
			Base::set_capacity(targetCapacity);
			Base::set_data(newData);
		}

	public:

#pragma region Constructors

		using Base::Base;

		constexpr SwissHashmap() noexcept : Base(), controls() {
			if (controls.get_capacity() != 0)
				controls.fill_construct(empty_control, controls.get_capacity());
		}

		constexpr explicit SwissHashmap(const INDEX initialCapacity)
			noexcept (noexcept(Base(initialCapacity)) && noexcept(Controls(initialCapacity)))
			requires is_dynamic
		: Base(initialCapacity), controls(initialCapacity)
		{
			if (controls.get_capacity() != 0)
				controls.fill_construct(empty_control, controls.get_capacity());
		}

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr bool contains(const T& key) const noexcept (noexcept(find(key))) {
			return Base::is_valid_index(find(key));
		}

		[[nodiscard]] constexpr INDEX find(const T& key) const noexcept (noexcept(Algorithms::hash(key)) && is_nothrow_equal) {
			const INDEX capacity = Base::get_capacity(); require(capacity > 0);
			const uint64_t hash = Algorithms::hash(key);
			const auto start = static_cast<INDEX>(hash % capacity);
			const uint8_t keyFingerprint = fingerprint(hash);
			const T* const data = Base::get_data(); require(data != nullptr);
			for (INDEX group = 0; group < capacity;) {
				const INDEX groupSize = capacity - group < group_width ? capacity - group : group_width;
				Bitmask<uint16_t> matches{0};
				Bitmask<uint16_t> empties{0};
				for (INDEX lane = 0; lane < groupSize; ++lane) {
					const INDEX index = wrap(start, group + lane, capacity);
					if (const uint8_t control = controls.get(index); control == empty_control)
						empties.set(lane);
					else if (control == keyFingerprint && Base::tracked.get_bit_at(index))
						matches.set(lane);
				}
				for (auto lane = static_cast<INDEX>(matches.index_of_trailing_one()); lane < groupSize;
					lane = static_cast<INDEX>(matches.index_of_trailing_one_after(lane))) {
					const INDEX index = wrap(start, group + lane, capacity);
					if (key == data[index])
						return index;
				}
				if (static_cast<INDEX>(empties.index_of_trailing_one()) < groupSize)
					return invalid_index;
				group += groupSize;
			}

			return invalid_index;
		}

		[[nodiscard]] constexpr INDEX find_occupied(const T& key) const noexcept (noexcept(Algorithms::hash(key)) && is_nothrow_equal) {
			const INDEX capacity = Base::get_capacity(); require(capacity > 0);
			const uint64_t hash = Algorithms::hash(key);
			const auto start = static_cast<INDEX>(hash % capacity);
			const uint8_t keyFingerprint = fingerprint(hash);
			const T* const data = Base::get_data(); require(data != nullptr);

			for (INDEX group = 0;;) {
				const INDEX groupSize = capacity - group < group_width ? capacity - group : group_width;
				Bitmask<uint16_t> matches{0};
				for (INDEX lane = 0; lane < groupSize; ++lane) {
					if (const INDEX index = wrap(start, group + lane, capacity); controls.get(index) == keyFingerprint)
						matches.set(lane);
				}
				for (auto lane = static_cast<INDEX>(matches.index_of_trailing_one()); lane < groupSize;
					lane = static_cast<INDEX>(matches.index_of_trailing_one_after(lane))) {
					const INDEX index = wrap(start, group + lane, capacity);
					if (key == data[index])
						return index;
				}
				group += groupSize;
				if (group == capacity)
					group = 0;
			}
		}

		[[nodiscard]] constexpr INDEX find_unoccupied(const T& key) const noexcept (noexcept(Algorithms::hash(key))) {
			const INDEX capacity = Base::get_capacity(); require(capacity > 0);
			const auto start = static_cast<INDEX>(Algorithms::hash(key) % capacity);
			INDEX firstDeleted = invalid_index;
			for (INDEX group = 0; group < capacity;) {
				const INDEX groupSize = capacity - group < group_width ? capacity - group : group_width;
				Bitmask<uint16_t> empties{0};
				Bitmask<uint16_t> deleted{0};
				for (INDEX lane = 0; lane < groupSize; ++lane) {
					if (const uint8_t control = controls.get(wrap(start, group + lane, capacity)); control == empty_control)
						empties.set(lane);
					else if (control == deleted_control)
						deleted.set(lane);
				}

				const auto emptyLane = static_cast<INDEX>(empties.index_of_trailing_one());
				const auto deletedLane = static_cast<INDEX>(deleted.index_of_trailing_one());
				if (firstDeleted != invalid_index && emptyLane < groupSize)
					return firstDeleted;
				if (deletedLane < emptyLane && deletedLane < groupSize)
					return firstDeleted != invalid_index ? firstDeleted : wrap(start, group + deletedLane, capacity);
				if (emptyLane < groupSize)
					return firstDeleted != invalid_index ? firstDeleted : wrap(start, group + emptyLane, capacity);
				if (firstDeleted == invalid_index && deletedLane < groupSize)
					firstDeleted = wrap(start, group + deletedLane, capacity);

				group += groupSize;
			}

			return firstDeleted;
		}

		/// @details Expects the size to not be equal to the capacity
		/// @brief Inserts a copy of @p key into an available slot.
		constexpr INDEX insert(const T& key)
			noexcept (noexcept(find_unoccupied(key)) && noexcept(insert_at(key, INDEX{})))
		{
			const INDEX index = find_unoccupied(key); require(Base::is_valid_index(index));
			insert_at(key, index);
			return index;
		}

		/// @details Requires this->get_size() != this->get_capacity()
		/// @details Requires !contains(@p key)
		/// @brief Inserts @p key into an available slot by move.
		constexpr INDEX insert(T&& key)
			noexcept (noexcept(find_unoccupied(key)) && noexcept(insert_at(std::move(key), INDEX{})))
		{
			const INDEX index = find_unoccupied(key); require(Base::is_valid_index(index));
			insert_at(std::forward<T>(key), index);
			return index;
		}

		/// @details Requires this->is_valid_index(@p index)
		[[nodiscard]] constexpr bool can_insert_at(const INDEX index) const noexcept {
			require(Base::is_valid_index(index));
			return !Base::is_tracking(index);
		}

		/// @details Requires this->is_valid_index(@p index)
		constexpr void insert_at(const T& key, const INDEX index)
			noexcept (std::is_nothrow_copy_constructible_v<T> && noexcept(Algorithms::hash(key)))
		{
			require(Base::is_valid_index(index));
			const uint8_t keyFingerprint = fingerprint(Algorithms::hash(key));
			copy_construct_at(Base::get_data() + index, key);
			controls.get(index) = keyFingerprint;
			Base::track(index);
			Base::set_size(Base::get_size() + 1);
		}

		/// @pre @c this->is_valid_index(index)
		constexpr void insert_at(T&& key, const INDEX index)
			noexcept (std::is_nothrow_move_constructible_v<T> && noexcept(Algorithms::hash(key)))
		{
			require(Base::is_valid_index(index));
			const uint8_t keyFingerprint = fingerprint(Algorithms::hash(key));
			move_construct_at(Base::get_data() + index, key);
			controls.get(index) = keyFingerprint;
			Base::track(index);
			Base::set_size(Base::get_size() + 1);
		}

		/// @details Requires this->is_valid_index(@p index)
		[[nodiscard]] constexpr bool can_remove_at(const INDEX index) const noexcept {
			require(Base::is_valid_index(index));
			return Base::is_tracking(index);
		}

		/// @details Requires this->contains(@p key)
		constexpr void remove(const T& key) noexcept (noexcept(contains(key)) && noexcept(find_occupied(key)) && noexcept(remove_at(INDEX{}))) {
			require(contains(key));
			remove_at(find_occupied(key));
		}

		/// @details Requires this->is_valid_index(@p index)
		constexpr void remove_at(const INDEX index) noexcept (std::is_nothrow_destructible_v<T>) {
			require(Base::is_valid_index(index));
			if constexpr (!std::is_trivially_destructible_v<T>)
				destroy_at(Base::get_data() + index);
			controls.get(index) = deleted_control;
			Base::untrack(index);
			Base::set_size(Base::get_size() - 1);
		}

		/// @details Requires this->get_size() != this->get_capacity() || contains(@p key)
		/// @brief Returns the existing index for @p key or inserts a copy if absent.
		constexpr INDEX upsert(const T& key)
			noexcept (noexcept(find(key)) && noexcept(insert(key)))
		{
			const INDEX index = find(key);
			return Base::is_valid_index(index) ? index : insert(key);
		}

		/// @details Requires this->get_size() != this->get_capacity() || contains(@p key)
		/// @brief Returns the existing index for @p key or moves it into a new slot.
		constexpr INDEX upsert(T&& key)
			noexcept (noexcept(find(key)) && noexcept(insert(std::move(key))))
		{
			const INDEX index = find(key);
			return Base::is_valid_index(index) ? index : insert(std::forward<T>(key));
		}

#pragma region Memory Management

		constexpr void double_capacity()
			noexcept (concepts::NothrowResizableStorage<Base> && is_nothrow_relocatable)
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Base::get_capacity() << 1);
		}

		constexpr void empty() noexcept {
			Base::empty();
			controls.fill_assign(empty_control, controls.get_capacity());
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
			SwissHashmap map(8);
			const INDEX first = map.insert(VALUE{ 1 });
			const INDEX second = map.insert(VALUE{ 9 });
			if (first == invalid_index || second == invalid_index || first == second
				|| map.find(VALUE{ 1 }) != first || map.find_occupied(VALUE{ 9 }) != second
				|| map.find_unoccupied(VALUE{ 17 }) == invalid_index || map.should_grow())
				return false;

			if (map.upsert(VALUE{ 1 }) != first || map.get_size() != 2)
				return false;
			map.remove(VALUE{ 1 });
			if (map.find(VALUE{ 1 }) != invalid_index || map.find(VALUE{ 9 }) != second)
				return false;
			const INDEX reused = map.insert(VALUE{ 17 });
			if (reused != first || map.find(VALUE{ 17 }) != reused)
				return false;

			map.grow(16);
			if (map.get_capacity() != 16 || map.find(VALUE{ 9 }) == invalid_index
				|| map.find(VALUE{ 17 }) == invalid_index)
				return false;
			map.resize(8);
			if (map.get_capacity() != 8 || map.find(VALUE{ 9 }) == invalid_index)
				return false;
			map.empty();
			return map.get_size() == 0;
		}

#pragma endregion

#pragma endregion

	};
}