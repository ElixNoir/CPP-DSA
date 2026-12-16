#pragma once

#include "BinaryTree.hpp"
#include "../General/KeyValuePair.hpp"

#include <utility>

namespace DSA {

	namespace concepts {

		template <typename T>
		concept BinarySearchTreeNode = BinaryTreeValueNode<T>;

	}

	template <concepts::KeyValuePair KEY_VALUE_PAIR, std::unsigned_integral NODE_REFERENCE_TYPE = uint32_t>
	using BinarySearchTreeNode = BinaryTreeValueNode<KEY_VALUE_PAIR, NODE_REFERENCE_TYPE>;

	/** @brief A binary search tree storing key-value pairs in indexed tree nodes. */
	template <concepts::ContainerPolicy ContainerPolicy, concepts::KeyValuePair KEY_VALUE_PAIR>
		requires std::is_nothrow_destructible_v<KEY_VALUE_PAIR>
	class BinarySearchTree : public BinaryTree<ContainerPolicy, BinarySearchTreeNode<KEY_VALUE_PAIR, typename ContainerPolicy::INDEX>> {
	public:

#pragma region Definitions

		using Base = BinaryTree<ContainerPolicy, BinarySearchTreeNode<KEY_VALUE_PAIR, typename ContainerPolicy::INDEX>>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;
		using KEY = KEY_VALUE_PAIR::KEY;
		using VALUE = KEY_VALUE_PAIR::VALUE;

		constexpr static INDEX invalid_index = Base::invalid_index;
		constexpr static bool is_nothrow_comparable = requires(const KEY& left, const KEY& right) {
			{ left == right } noexcept -> std::convertible_to<bool>;
			{ left < right } noexcept -> std::convertible_to<bool>;
			{ left > right } noexcept -> std::convertible_to<bool>;
		};

#pragma endregion

	protected:

#pragma region Methods

		constexpr void replace_child(const INDEX parentIndex, const INDEX oldIndex, const INDEX newIndex) noexcept {
			if (parentIndex == invalid_index)
				Base::set_root(newIndex);
			else if (T& parent = Base::get(parentIndex); parent.left == oldIndex)
				parent.left = newIndex;
			else
				parent.right = newIndex;
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors
		
		using Base::Base;

#pragma endregion

#pragma region Methods

#pragma region Add & Remove

		/// @brief Adds a key-value pair.
		/// @details Use @ref add_root when there is no root.
		/// @see add_root(const T&)
		[[nodiscard]] constexpr INDEX add(const KEY_VALUE_PAIR& keyValuePair)
			noexcept (noexcept(add(keyValuePair, Base::get_root())))
		{
			return add(keyValuePair, Base::get_root());
		}

		/// @brief Adds a key-value pair using @p rootIndex as the root to start at.
		/// @details Use @ref add_root when there is no root.
		/// @see add_root(const T&)
		[[nodiscard]] constexpr INDEX add(const KEY_VALUE_PAIR& keyValuePair, const INDEX rootIndex)
			noexcept (is_nothrow_comparable && noexcept(Base::allocate(keyValuePair)))
		{
			require(rootIndex != invalid_index);
			require(Base::has_root());

			const INDEX parentIndex = find_parent_for(keyValuePair.key, rootIndex);
			const INDEX newIndex = Base::allocate(keyValuePair);
			if (T& parent = Base::get(parentIndex); keyValuePair.key < parent.value.key)
				parent.left = newIndex;
			else
				parent.right = newIndex;

			return newIndex;
		}

		/// @brief Adds a key-value pair.
		/// @details Use @ref add_root when there is no root.
		/// @see add_root(T&&)
		[[nodiscard]] constexpr INDEX add(KEY_VALUE_PAIR&& keyValuePair)
			noexcept (noexcept(add(std::move(keyValuePair), Base::get_root())))
		{
			return add(std::move(keyValuePair), Base::get_root());
		}

		/// @brief Adds a key-value pair using @p rootIndex as the root to start at.
		/// @details Use @ref add_root when there is no root.
		/// @see add_root(T&&)
		[[nodiscard]] constexpr INDEX add(KEY_VALUE_PAIR&& keyValuePair, const INDEX rootIndex)
			noexcept (is_nothrow_comparable && noexcept(Base::allocate(std::move(keyValuePair))))
		{
			require(rootIndex != invalid_index);
			require(Base::has_root());

			const INDEX parentIndex = find_parent_for(keyValuePair.key, rootIndex);
			const bool insertLeft = keyValuePair.key < Base::get(parentIndex).value.key;
			const INDEX newIndex = Base::allocate(std::move(keyValuePair));
			if (T& parent = Base::get(parentIndex); insertLeft)
				parent.left = newIndex;
			else
				parent.right = newIndex;

			return newIndex;
		}

		/// @brief Adds a key-value pair as the root.
		/// @details Use @ref add if there is a root.
		/// @see add(const T&)
		[[nodiscard]] constexpr INDEX add_as_root(const KEY_VALUE_PAIR& keyValuePair)
			noexcept (noexcept(Base::allocate(keyValuePair)))
		{
			require(!Base::has_root());

			const INDEX index = Base::allocate(keyValuePair);
			Base::set_root(index);
			return index;
		}

		/// @brief Adds a key-value pair as the root.
		/// @details Use @ref add if there is a root.
		/// @see add(T&&)
		[[nodiscard]] constexpr INDEX add_as_root(KEY_VALUE_PAIR&& keyValuePair)
			noexcept (noexcept(Base::allocate(std::move(keyValuePair))))
		{
			require(!Base::has_root());

			const INDEX index = Base::allocate(std::move(keyValuePair));
			Base::set_root(index);
			return index;
		}

		/// @brief Removes the left node, which is also a leaf, whose parent node is at @p index.
		/// @see remove(const INDEX)
		constexpr void remove_leaf_left(const INDEX index) noexcept {
			require(index != invalid_index);
			require(Base::has_root());

			T& node = Base::get(index);
			Base::deallocate(node.left);
			node.left = invalid_index;
		}

		/// @brief Removes the right node, which is also a leaf, whose parent node is at @p index.
		/// @see remove(const INDEX)
		constexpr void remove_leaf_right(const INDEX index) noexcept {
			require(index != invalid_index);
			require(Base::has_root());

			T& node = Base::get(index);
			Base::deallocate(node.right);
			node.right = invalid_index;
		}

		/// @brief Removes the root.
		/// @see remove(const INDEX)
		constexpr void remove_root() noexcept {
			require(Base::has_root());
			remove(Base::get_root());
		}

		/// @brief Removes a node at the given index.
		/// @details Optionally, use @ref remove_root or the key variant of @ref remove.
		/// @see remove(const KEY&)
		/// @see remove_root()
		constexpr void remove(const INDEX index) noexcept {
			require(index != invalid_index);
			require(index < Base::get_allocated_top());

			const INDEX parentIndex = find_parent_for(Base::get(index), Base::get_root());
			require(parentIndex != invalid_index || Base::get_root() == index);
			const T& node = Base::get(index);
			const INDEX leftIndex = node.left;
			const INDEX rightIndex = node.right;

			if (leftIndex == invalid_index || rightIndex == invalid_index) {
				replace_child(parentIndex, index, leftIndex != invalid_index ? leftIndex : rightIndex);
				Base::deallocate(index);
				return;
			}

			INDEX successorParent = index;
			INDEX successor = rightIndex;
			while (Base::get(successor).left != invalid_index) {
				successorParent = successor;
				successor = Base::get(successor).left;
			}

			const INDEX successorRight = Base::get(successor).right;
			if (successorParent != index) {
				Base::get(successorParent).left = successorRight;
				Base::get(successor).right = rightIndex;
			}
			Base::get(successor).left = leftIndex;
			replace_child(parentIndex, index, successor);
			Base::deallocate(index);
		}

		/// @brief Removes a node given its key.
		/// @details Optionally, use @ref remove_root or the index variant of @ref remove.
		/// @see remove(const INDEX)
		/// @see remove_root()
		constexpr void remove(const KEY& key) noexcept (is_nothrow_comparable) {
			const INDEX index = find(key);
			if (index == invalid_index)
				return;

			remove(index);
		}

#pragma endregion

#pragma region Ceiling, Find, Floor, Insert, & Upsert

		[[nodiscard]] constexpr INDEX ceiling(const KEY& key) const noexcept (is_nothrow_comparable) {
			return ceiling(key, Base::get_root());
		}

		[[nodiscard]] constexpr INDEX ceiling(const KEY& key, INDEX rootIndex) const noexcept (is_nothrow_comparable) {
			INDEX candidate = invalid_index;
			while (rootIndex != invalid_index) {
				if (const T& node = Base::get(rootIndex); key == node.value.key)
					return rootIndex;
				else if (key < node.value.key) {
					candidate = rootIndex;
					rootIndex = node.left;
				}
				else
					rootIndex = node.right;
			}

			return candidate;
		}

		[[nodiscard]] constexpr INDEX find(const KEY& key) const noexcept (is_nothrow_comparable) {
			return find(key, Base::get_root());
		}

		[[nodiscard]] constexpr INDEX find(const KEY& key, INDEX rootIndex) const noexcept (is_nothrow_comparable) {
			while (rootIndex != invalid_index) {
				const T& node = Base::get(rootIndex);
				if (node.value.key == key)
					return rootIndex;
				rootIndex = (node.value.key > key) ? node.left : node.right;
			}

			return invalid_index;
		}

		[[nodiscard]] constexpr INDEX find_parent_for(const KEY& key) const noexcept (is_nothrow_comparable) {
			return find_parent_for(key, Base::get_root());
		}

		[[nodiscard]] constexpr INDEX find_parent_for(const KEY& key, INDEX rootIndex) const noexcept (is_nothrow_comparable) {
			INDEX parentIndex = invalid_index;
			while (rootIndex != invalid_index) {
				const T& node = Base::get(rootIndex);
				parentIndex = rootIndex;
				if (key < node.value.key)
					rootIndex = node.left;
				else
					rootIndex = node.right;
			}

			return parentIndex;
		}

		[[nodiscard]] constexpr INDEX floor(const KEY& key) const noexcept (is_nothrow_comparable) {
			return floor(key, Base::get_root());
		}

		[[nodiscard]] constexpr INDEX floor(const KEY& key, INDEX rootIndex) const noexcept (is_nothrow_comparable) {
			INDEX candidateIndex = invalid_index;
			while (rootIndex != invalid_index) {
				if (const T& node = Base::get(rootIndex); key == node.value.key)
					return rootIndex;
				else if (key > node.value.key) {
					candidateIndex = rootIndex;
					rootIndex = node.right;
				}
				else
					rootIndex = node.left;
			}

			return candidateIndex;
		}

		[[nodiscard]] constexpr INDEX insert(const KEY_VALUE_PAIR& keyValuePair)
			noexcept (noexcept(add(keyValuePair)))
		{
			return add(keyValuePair);
		}

		[[nodiscard]] constexpr INDEX insert(const KEY_VALUE_PAIR& keyValuePair, const INDEX rootIndex)
			noexcept (noexcept(add(keyValuePair, rootIndex)))
		{
			return add(keyValuePair, rootIndex);
		}

		[[nodiscard]] constexpr INDEX insert(KEY_VALUE_PAIR&& keyValuePair)
			noexcept (noexcept(add(std::move(keyValuePair))))
		{
			return add(std::move(keyValuePair));
		}

		[[nodiscard]] constexpr INDEX insert(KEY_VALUE_PAIR&& keyValuePair, const INDEX rootIndex)
			noexcept (noexcept(add(std::move(keyValuePair), rootIndex)))
		{
			return add(std::move(keyValuePair), rootIndex);
		}

		[[nodiscard]] constexpr INDEX upsert(const KEY_VALUE_PAIR& keyValuePair)
			noexcept(is_nothrow_comparable && std::is_nothrow_copy_assignable_v<VALUE>
				&& noexcept(Base::allocate(keyValuePair)))
		{
			INDEX index = Base::get_root();
			if (index == invalid_index) {
				const INDEX newRoot = Base::allocate(keyValuePair);
				Base::set_root(newRoot);
				return newRoot;
			}

			while (true) {
				T& node = Base::get(index);
				KEY& currentKey = node.value.key;
				if (currentKey == keyValuePair.key) {
					node.value.value = keyValuePair.value;
					return index;
				}
				if (currentKey > keyValuePair.key) {
					INDEX leftIndex = node.left;
					if (leftIndex != invalid_index)
						index = leftIndex;
					else {
						INDEX newIndex = Base::allocate(keyValuePair);
						Base::get(index).left = newIndex;
						return newIndex;
					}
				}
				else {
					INDEX rightIndex = node.right;
					if (rightIndex != invalid_index)
						index = rightIndex;
					else {
						INDEX newIndex = Base::allocate(keyValuePair);
						Base::get(index).right = newIndex;
						return newIndex;
					}
				}
			}
		}

		[[nodiscard]] constexpr INDEX upsert(KEY_VALUE_PAIR&& keyValuePair)
			noexcept(is_nothrow_comparable && std::is_nothrow_move_assignable_v<VALUE>
				&& noexcept(Base::allocate(std::move(keyValuePair))))
		{
			INDEX index = Base::get_root();
			if (index == invalid_index) {
				const INDEX newRoot = Base::allocate(std::move(keyValuePair));
				Base::set_root(newRoot);
				return newRoot;
			}

			while (true) {
				T& node = Base::get(index);
				KEY& currentKey = node.value.key;
				if (currentKey == keyValuePair.key) {
					node.value.value = std::move(keyValuePair.value);
					return index;
				}
				if (currentKey > keyValuePair.key) {
					INDEX leftIndex = node.left;
					if (leftIndex != invalid_index)
						index = leftIndex;
					else {
						INDEX newIndex = Base::allocate(std::move(keyValuePair));
						Base::get(index).left = newIndex;
						return newIndex;
					}
				}
				else {
					INDEX rightIndex = node.right;
					if (rightIndex != invalid_index)
						index = rightIndex;
					else {
						INDEX newIndex = Base::allocate(std::move(keyValuePair));
						Base::get(index).right = newIndex;
						return newIndex;
					}
				}
			}
		}

#pragma endregion

#pragma region Testing

		[[nodiscard]] static bool run_tests()
			requires (Base::is_dynamic && !std::is_void_v<VALUE> && is_nothrow_comparable
				&& requires { KEY{ 1 }; VALUE{ 1 }; })
		{
			BinarySearchTree tree(16);
			[[maybe_unused]] const INDEX root = tree.add_as_root(KEY_VALUE_PAIR{ KEY{ 4 }, VALUE{ 40 } });
			[[maybe_unused]] const INDEX left = tree.add(KEY_VALUE_PAIR{ KEY{ 2 }, VALUE{ 20 } });
			[[maybe_unused]] const INDEX right = tree.add(KEY_VALUE_PAIR{ KEY{ 6 }, VALUE{ 60 } });
			[[maybe_unused]] const INDEX leftLeaf = tree.add(KEY_VALUE_PAIR{ KEY{ 1 }, VALUE{ 10 } });
			[[maybe_unused]] const INDEX rightLeft = tree.add(KEY_VALUE_PAIR{ KEY{ 5 }, VALUE{ 50 } });
			[[maybe_unused]] const INDEX rightRight = tree.add(KEY_VALUE_PAIR{ KEY{ 7 }, VALUE{ 70 } });
			[[maybe_unused]] const INDEX leftRight = tree.add(KEY_VALUE_PAIR{ KEY{ 3 }, VALUE{ 30 } });
			if (tree.get_size() != 7 || tree.value_of(tree.find(KEY{ 5 })).value != VALUE{ 50 }
				|| tree.find(KEY{ 8 }) != invalid_index || tree.floor(KEY{ 4 }) != tree.get_root()
				|| tree.ceiling(KEY{ 4 }) != tree.get_root())
				return false;

			tree.remove(KEY{ 4 });
			if (tree.get_size() != 6 || tree.find(KEY{ 4 }) != invalid_index
				|| tree.find(KEY{ 5 }) == invalid_index || tree.find(KEY{ 1 }) == invalid_index)
				return false;
			tree.remove(KEY{ 1 });
			const INDEX inserted = tree.insert(KEY_VALUE_PAIR{ KEY{ 8 }, VALUE{ 80 } });
			if (tree.find(KEY{ 8 }) != inserted || tree.value_of(inserted).value != VALUE{ 80 })
				return false;
			tree.remove_root();
			if (tree.get_root() == invalid_index || tree.find(KEY{ 8 }) == invalid_index)
				return false;
			tree.empty();
			return tree.is_empty() && tree.get_root() == invalid_index;
		}

#pragma endregion

#pragma endregion

	};

}
