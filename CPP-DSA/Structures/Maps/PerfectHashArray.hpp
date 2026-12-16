#pragma once

#include "../Lists/Bitset.hpp"
#include "../General/Container.hpp"
#include "../../Algorithms/Memory/hash.hpp"
#include "../../Algorithms/Hashes.hpp"
#include "../General/Iterator.hpp"
#include "../General/KeyValuePair.hpp"

#include <initializer_list>
#include <memory>

namespace DSA { // TODO

	/**
	 * @brief A perfect-hash table whose seed is adjusted until the input keys occupy unique slots.
	 *
	 * @tparam CONTAINER_POLICY Storage policy for key-value pairs.
	 * @tparam KEY_VALUE_PAIR Pair type; its destructor must not throw.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, concepts::KeyValuePair KEY_VALUE_PAIR>
		requires std::is_nothrow_destructible_v<KEY_VALUE_PAIR>
	class StaticPerfectHashArray : public CONTAINER_POLICY::template STRUCTURE<KEY_VALUE_PAIR> {
	public:

#pragma region Definitions

		using Base = CONTAINER_POLICY::template STRUCTURE<KEY_VALUE_PAIR>;
		using typename Base::INDEX;
		using typename Base::T;

		using KEY = typename T::KEY;
		using VALUE = typename T::VALUE;

		constexpr static bool is_dynamic = Base::is_dynamic;

	protected:

		Bitset<CONTAINER_POLICY> occupied;
		INDEX size = 0;

#pragma endregion

	protected:

#pragma region Properties

		size_t seed = FNV1aOffset;

#pragma endregion

#pragma region Methods

		constexpr void clear_entries() noexcept {
			if constexpr (!std::is_trivially_destructible_v<T>)
				for (const INDEX index : occupied.ones())
					destroy_at(Base::get_data() + index);
			occupied.zero();
			size = 0;
		}

		/*
		template <ResizeOperation RESIZE_OPERATION>
			requires (RESIZE_OPERATION != ResizeOperation::UNKNOWN)
		constexpr void helper_resize(const INDEX newCapacity)
			noexcept(concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{

		}
		*/

#pragma endregion

	public:

#pragma region Constructors & Destructors

		constexpr StaticPerfectHashArray(std::initializer_list<T> list)
		{
			occupied.zero();
			overwrite(list);
		}

		constexpr ~StaticPerfectHashArray() noexcept {
			clear_entries();
		}

#pragma endregion

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr size_t get_seed() const noexcept {
			return seed;
		}

		[[nodiscard]] constexpr INDEX get_size() const noexcept {
			return size;
		}

#pragma endregion

#pragma region Contains, Find, Hash Of, Overwrite, & Rehash

		// TODO: specialize such that bitset is not required?

		[[nodiscard]] constexpr bool contains(const KEY& key) const
			noexcept (noexcept(Algorithms::hash(std::declval<const KEY&>(), std::declval<size_t>()))
				&& noexcept(std::declval<const KEY&>() == std::declval<const KEY&>()))
		{
			const INDEX index = hash_of(key);
			return occupied.get_bit_at(index) != 0 && key == Base::get(index).key;
		}

		[[nodiscard]] constexpr T* find(const KEY& key)
			noexcept (noexcept(Algorithms::hash(std::declval<const KEY&>(), std::declval<size_t>()))
				&& noexcept(std::declval<const KEY&>() == std::declval<const KEY&>()))
		{
			const INDEX index = hash_of(key);
			if (occupied.get_bit_at(index) == 0)
				return nullptr;
			T* entry = &Base::get(index);
			return key == entry->key ? entry : nullptr;
		}

		[[nodiscard]] constexpr const T* find(const KEY& key) const
			noexcept (noexcept(Algorithms::hash(std::declval<const KEY&>(), std::declval<size_t>()))
				&& noexcept(std::declval<const KEY&>() == std::declval<const KEY&>()))
		{
			const INDEX index = hash_of(key);
			if (occupied.get_bit_at(index) == 0)
				return nullptr;
			const T* entry = &Base::get(index);
			return key == entry->key ? entry : nullptr;
		}

		[[nodiscard]] constexpr INDEX hash_of(const KEY& key) const
			noexcept (noexcept(Algorithms::hash(std::declval<const KEY&>(), std::declval<size_t>()))) {
			return Algorithms::hash(key, seed) % Base::get_capacity();
		}

		[[nodiscard]] constexpr INDEX hash_of_when_capacity_power_2(const KEY& key) const
			noexcept (noexcept(Algorithms::hash(std::declval<const KEY&>(), std::declval<size_t>()))) {
			return Algorithms::hash(key, seed) & (Base::get_capacity() - 1);
		}

		constexpr void overwrite(std::initializer_list<T> list) {
			overwrite(list.begin(), list.size());
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void overwrite(ITERATOR begin, const INDEX count) {
			clear_entries();
			const INDEX capacity = Base::get_capacity();

			Bitset<CONTAINER_POLICY> visited(
				(capacity + Bitmask<>::bit_count - 1)
				>> Bitmask<>::bit_shift
			);

			visited.zero();

			while (true) {
				bool collision = false;

				ITERATOR cursor = begin;
				for (INDEX i = 0; i < count; ++i, ++cursor) {
					const T& entry = *cursor;
					const size_t index = hash_of(entry.key);

					Bitmask<>& bitmask = visited.get_bitmask_from_bitIndex(index);

					const INDEX bit = index & (Bitmask<>::bit_count - 1);
					if (bitmask.get(bit)) {
						collision = true;
						break;
					}

					bitmask.set(bit);
				}

				if (!collision)
					break;

				++seed;
				visited.zero();
			}

			const ITERATOR end = begin + count;
			try {
				for (; begin < end; ++begin) {
					const INDEX index = hash_of(begin->key);
					copy_construct_at(Base::get_data() + index, *begin);
					occupied.set_bit_at(index);
					++size;
				}
			}
			catch (...) {
				clear_entries();
				throw;
			}
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void rehash(ITERATOR begin, const INDEX count) {
			std::allocator<T> allocator;
			T* const entries = allocator.allocate(count);
			INDEX constructed = 0;
			try {
				for (; constructed < count; ++constructed, ++begin)
					copy_construct_at(entries + constructed, *begin);
			}
			catch (...) {
				destroy_range(entries, entries + constructed);
				allocator.deallocate(entries, count);
				throw;
			}

			overwrite(entries, count);
			destroy_range(entries, entries + count);
			allocator.deallocate(entries, count);
		}

#pragma endregion

#pragma region Memory Management

		/* TODO
		constexpr void double_capacity()
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			grow(Base::get_capacity() << 1);
		}

		constexpr void expand(const float ratio = 1.5)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			grow(Math::ceiling(Base::get_capacity() * ratio));
		}

		constexpr void empty() noexcept {
			Base::zero();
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
			if (newCapacity >= Base::get_capacity())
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
			helper_resize<ResizeOperation::SHRINK>(newCapacity);
		}
		*/

#pragma endregion

#pragma region Setters

		constexpr void set_seed(const INDEX newSeed) noexcept {
			seed = newSeed;
		}

#pragma endregion

#pragma region Testing

		[[nodiscard]] static bool run_tests()
			requires (!is_dynamic && std::is_copy_constructible_v<T>
				&& requires { KEY{ 1 }; VALUE{ 1 }; })
		{
			StaticPerfectHashArray table{
				T{ KEY{ 1 }, VALUE{ 10 } },
				T{ KEY{ 2 }, VALUE{ 20 } },
				T{ KEY{ 3 }, VALUE{ 30 } }
			};
			if (table.get_size() != 3 || !table.contains(KEY{ 1 }) || !table.contains(KEY{ 2 })
				|| !table.contains(KEY{ 3 }) || table.find(KEY{ 2 }) == nullptr
				|| table.find(KEY{ 2 })->value != VALUE{ 20 })
				return false;

			const T replacement[]{ T{ KEY{ 4 }, VALUE{ 40 } }, T{ KEY{ 5 }, VALUE{ 50 } } };
			table.overwrite(replacement, 2);
			if (table.get_size() != 2 || table.contains(KEY{ 1 }) || !table.contains(KEY{ 4 })
				|| !table.contains(KEY{ 5 }))
				return false;

			const T rehashed[]{ T{ KEY{ 6 }, VALUE{ 60 } }, T{ KEY{ 7 }, VALUE{ 70 } } };
			table.rehash(rehashed, 2);
			return table.get_size() == 2 && !table.contains(KEY{ 4 })
				&& table.find(KEY{ 6 }) != nullptr && table.find(KEY{ 6 })->value == VALUE{ 60 }
			&& table.find(KEY{ 7 }) != nullptr && table.find(KEY{ 7 })->value == VALUE{ 70 };
		}

#pragma endregion

#pragma endregion

	};

}