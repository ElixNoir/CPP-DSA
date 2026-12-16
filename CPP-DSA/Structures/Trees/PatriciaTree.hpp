#pragma once

#pragma region Dependencies

#include "../Miscellaneous/String.hpp"
#include "BinaryTree.hpp"

#include <memory>
#include <vector>

#pragma endregion

namespace DSA {

	namespace concepts {

		template <typename T>
		concept PatriciaTreeNode = BinaryTreeValueNode<T> && requires(T t) {

			typename T::T;

			{ t.bit_index } -> std::same_as<uint32_t>;

		};

		template <typename T>
		concept PatriciaTreeKey = HasSize<T>;

	}

	template <concepts::PatriciaTreeKey T_, std::unsigned_integral NODE_REFERENCE_TYPE = uint32_t>
	struct PatriciaTreeNode : BinaryTreeValueNode<T_, NODE_REFERENCE_TYPE> { // TODO

		using T = T_;

#pragma region Properties

		uint32_t bit_index = 0;

#pragma endregion

	};

	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T_ = const char*>
	class PatriciaTree : public BinaryTree<CONTAINER_POLICY, PatriciaTreeNode<T_, typename CONTAINER_POLICY::INDEX>> {
	public:

#pragma region Definitions

		using Base = BinaryTree<CONTAINER_POLICY, PatriciaTreeNode<T_, typename CONTAINER_POLICY::INDEX>>;
		using typename Base::INDEX;
		using typename Base::T;

		using KEY = T_;

#pragma endregion

	protected:

#pragma region Methods

		constexpr static bool get_bit(const KEY& key, const uint32_t bitIndex) noexcept {
			const size_t bytePosition = static_cast<size_t>(bitIndex) >> 3;
			if (bytePosition == key.get_capacity())
				return (bitIndex & 7) == 0;
			if (bytePosition > key.get_capacity())
				return false;
			return (static_cast<uint8_t>(key[bytePosition]) >> (7 - (bitIndex & 7))) & 1;
		}

		constexpr static uint32_t first_differing_bit(const KEY& key1, const KEY& key2) noexcept {
			const size_t maxSize = key1.get_capacity() > key2.get_capacity() ? key1.get_capacity() : key2.get_capacity();
			const size_t maxBits = (maxSize << 3) + 1;
			for (size_t bitIndex = 0; bitIndex < maxBits; ++bitIndex)
				if (get_bit(key1, bitIndex) != get_bit(key2, bitIndex))
					return static_cast<uint32_t>(bitIndex);

			return std::numeric_limits<uint32_t>::max();
		}

		[[nodiscard]] constexpr INDEX search_closest(const KEY& key, const INDEX begin) const noexcept {
			INDEX index = begin;
			int64_t previousBit = -1;

			while (index != Base::invalid_index) {
				const T& node = Base::get(index);
				if (node.bit_index <= previousBit)
					break;
				previousBit = node.bit_index;
				const INDEX nextIndex = get_bit(key, static_cast<uint32_t>(previousBit)) ? node.right : node.left;
				if (nextIndex == index)
					break;
				index = nextIndex;
			}

			return index;
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		using Base::Base;

		~PatriciaTree() noexcept {
			if constexpr (!std::is_trivially_destructible_v<T>) {
				const INDEX allocatedTop = Base::get_allocated_top();
				for (INDEX index = 0; index < allocatedTop; ++index) {
					bool isFree = false;
					for (INDEX freeIndex = Base::get_free_root(); freeIndex != Base::invalid_index; freeIndex = Base::right_of(freeIndex)) {
						if (freeIndex == index) {
							isFree = true;
							break;
						}
					}
					if (!isFree)
						std::destroy_at(&Base::get(index));
				}
				Base::set_root(Base::invalid_index);
				Base::set_size(0);
			}
		}

#pragma endregion

#pragma region Methods

#pragma region Contains, Insert, & Remove

		[[nodiscard]] constexpr bool contains(const KEY& key) const noexcept {
			if (!Base::has_root())
				return false;

			const INDEX closest = search_closest(key, Base::get_root());
			return closest != Base::invalid_index && key == Base::get(closest).value;
		}

		constexpr void add(const KEY& key) noexcept {
			if (!Base::has_root()) {
				const INDEX newRoot = Base::allocate(key);
				T& node = Base::get(newRoot);
				node.bit_index = 0;
				node.left = node.right = newRoot;
				Base::set_root(newRoot);
				return;
			}

			const INDEX closest = search_closest(key, Base::get_root());
			if (key == Base::get(closest).value)
				return;
			const uint32_t diffBit = first_differing_bit(key, Base::get(closest).value);
			if (diffBit == std::numeric_limits<uint32_t>::max())
				return;

			INDEX parent = Base::invalid_index;
			INDEX index = Base::get_root();
			int64_t previousBit = -1;

			while (index != Base::invalid_index) {
				const T& node = Base::get(index);
				const uint32_t bitIndex = node.bit_index;
				if (bitIndex <= previousBit || bitIndex >= diffBit)
					break;

				previousBit = bitIndex;
				parent = index;
				index = get_bit(key, bitIndex) ? node.right : node.left;
			}

			const INDEX newIndex = Base::allocate(key);
			T& newNode = Base::get(newIndex);
			newNode.bit_index = diffBit;
			const bool branchBit = get_bit(key, diffBit);
			newNode.left = branchBit ? index : newIndex;
			newNode.right = branchBit ? newIndex : index;

			if (parent == Base::invalid_index)
				Base::set_root(newIndex);
			else {
				if (T& parentNode = Base::get(parent); get_bit(key, parentNode.bit_index))
					parentNode.right = newIndex;
				else
					parentNode.left = newIndex;
			}
		}

		constexpr bool remove(const KEY& key) {
			if (!Base::has_root())
				return false;

			const INDEX target = search_closest(key, Base::get_root());
			if (target == Base::invalid_index || !(key == Base::get(target).value))
				return false;

			std::vector<bool> visited(Base::get_allocated_top(), false);
			std::vector<INDEX> pending{ Base::get_root() };
			std::vector<INDEX> active;
			std::vector<KEY> remainingKeys;
			while (!pending.empty()) {
				const INDEX index = pending.back();
				pending.pop_back();
				if (index == Base::invalid_index || visited[index])
					continue;
				visited[index] = true;
				active.push_back(index);
				const T& node = Base::get(index);
				if (index != target)
					remainingKeys.push_back(node.value);
				pending.push_back(node.left);
				pending.push_back(node.right);
			}

			Base::set_root(Base::invalid_index);
			for (const INDEX index : active)
				Base::deallocate(index);
			for (const KEY& remainingKey : remainingKeys)
				add(remainingKey);

			return true;
		}

#pragma endregion

#pragma region Testing

		template <typename KEY_TYPE = T_>
		[[nodiscard]] static bool run_tests()
			requires (Base::is_dynamic && std::is_nothrow_destructible_v<KEY_TYPE>
				&& requires(const KEY_TYPE& key) {
					KEY_TYPE{ "a" };
					{ key == key } -> std::convertible_to<bool>;
					key.get_capacity();
					key[0];
				})
		{
			PatriciaTree tree(16);
			const KEY_TYPE alpha{ "alpha" };
			const KEY_TYPE alpine{ "alpine" };
			const KEY_TYPE beta{ "beta" };
			const KEY_TYPE zeta{ "zeta" };
			tree.add(alpha);
			tree.add(alpine);
			tree.add(beta);
			tree.add(zeta);
			if (tree.get_size() != 4 || !tree.contains(alpha) || !tree.contains(alpine)
				|| !tree.contains(beta) || !tree.contains(zeta) || tree.contains(KEY_TYPE{ "missing" }))
				return false;

			tree.add(beta);
			if (tree.get_size() != 4 || !tree.remove(alpine) || tree.remove(alpine)
				|| tree.contains(alpine) || tree.get_size() != 3)
				return false;

			tree.add(KEY_TYPE{ "alpine" });
			return tree.get_size() == 4 && tree.contains(KEY_TYPE{ "alpine" }) && tree.contains(zeta);
		}

#pragma endregion

#pragma endregion

	};

}