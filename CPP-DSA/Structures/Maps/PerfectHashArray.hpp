#pragma once

#include "../Lists/Bitset.hpp"
#include "../General/Container.hpp"
#include "../../Algorithms/Memory/hash.hpp"
#include "../../Algorithms/Hashes.hpp"
#include "../General/Iterator.hpp"
#include "../General/KeyValuePair.hpp"

#include <initializer_list>

namespace DSA { // TODO

	template <concepts::ContainerPolicy CONTAINER_POLICY, concepts::KeyValuePair KEY_VALUE_PAIR>
	class StaticPerfectHashArray : public CONTAINER_POLICY::template STRUCTURE<KEY_VALUE_PAIR> {
	public:

#pragma region Definitions

		using Base = CONTAINER_POLICY::template STRUCTURE<KEY_VALUE_PAIR>;
		using typename Base::INDEX;
		using typename Base::T;

		using KEY = T::KEY;
		using VALUE = T::VALUE;

		constexpr static bool is_dynamic = Base::is_dynamic;

#pragma endregion

	protected:

#pragma region Properties

		size_t seed = FNV1aOffset;

#pragma endregion

#pragma region Methods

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
			noexcept (concepts::NothrowResizableStorage<Base>)
		{
			overwrite(list);
		}

#pragma endregion

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr size_t get_seed() const noexcept {
			return seed;
		}

#pragma endregion

#pragma region Contains, Find, Hash Of, Overwrite, & Rehash

		[[nodiscard]] constexpr bool contains(KEY& key) const noexcept {
			return key == Base::get(hash_of(key)).key;
		}

		[[nodiscard]] constexpr KEY* find(KEY& key) noexcept {
			T* entry = &Base::get(hash_of(key));
			return key == entry->key ? entry : nullptr;
		}

		[[nodiscard]] constexpr const KEY* find(KEY key) const noexcept {
			const T* entry = &Base::get(hash_of(key));
			return key == entry->key ? entry : nullptr;
		}

		[[nodiscard]] constexpr INDEX hash_of(KEY key) const noexcept {
			return Algorithms::hash(key, seed) % Base::get_capacity();
		}

		[[nodiscard]] constexpr INDEX hash_of_when_capacity_power_2(KEY key) const noexcept {
			return Algorithms::hash(key, seed) & (Base::get_capacity() - 1);
		}

		constexpr void overwrite(std::initializer_list<T> list)
			noexcept (concepts::NothrowResizableStorage<Base>)
		{
			overwrite(list.begin(), list.size());
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void overwrite(ITERATOR begin, INDEX count)
			noexcept (concepts::NothrowResizableStorage<Base>)
		{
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

					Bitmask<>& bitmask = visited.bitmask_at(index);

					if (bitmask.get(index)) {
						collision = true;
						break;
					}

					bitmask.set(index);
				}

				if (!collision)
					break;

				++seed;
				visited.zero();
			}

			for (INDEX i = 0; i < count; ++i, ++begin)
				Base::get(hash_of(begin->key)) = *begin;
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void rehash(ITERATOR begin, const INDEX count)
			noexcept(concepts::NothrowResizableStorage<Base>)
		{
			const INDEX capacity = Base::get_capacity();
			Bitset<CONTAINER_POLICY> visited((capacity + Bitmask<>::bit_count - 1) >> Bitmask<>::bit_shift);
			visited.zero();

			while (true) {
				bool collision = false;

				ITERATOR cursor = begin;
				for (INDEX i = 0; i < count; ++i, ++cursor) {
					const INDEX index = hash_of(cursor->key);
					Bitmask<>& bitmask = visited.bitmask_at(index);

					if (bitmask.get(index)) {
						collision = true;
						break;
					}

					bitmask.set(index);
				}

				if (!collision)
					break;

				++seed;
				visited.zero();
			}

			for (INDEX i = 0; i < count; ++i, ++begin)
				Base::get(hash_of(begin->key)) = *begin;
		}

#pragma endregion

#pragma region Memory Management

		/*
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

		constexpr void set_seed(INDEX newSeed) noexcept {
			seed = newSeed;
		}

#pragma endregion

#pragma endregion

	};

}