#pragma once

#include "BinarySearchTree.hpp"

namespace DSA {

	namespace concepts {

		template <typename T>
		concept AVLTreeNode = BinarySearchTreeNode<T> && requires(T t) {

			{ t.height } -> std::same_as<uint16_t>;

		};

		template <typename T>
		concept ParentedAVLTreeNode = AVLTreeNode<T> && requires(T t) {

			{ t.parent } -> std::same_as<typename T::NODE_REFERENCE_TYPE>;

		};

	}

	template <concepts::KeyValuePair KEY_VALUE_PAIR, std::unsigned_integral NODE_REFERENCE_TYPE = uint32_t>
	struct AVLTreeNode : BinaryTreeNode<NODE_REFERENCE_TYPE> {

		using T = KEY_VALUE_PAIR;

#pragma region Properties

		uint16_t height = 1;
		KEY_VALUE_PAIR value;

#pragma endregion

	};

	template <concepts::KeyValuePair KEY_VALUE_PAIR, std::unsigned_integral NODE_REFERENCE_TYPE = uint32_t>
	struct ParentedAVLTreeNode : BinaryTreeNode<NODE_REFERENCE_TYPE> {

		using T = KEY_VALUE_PAIR;

#pragma region Properties

		NODE_REFERENCE_TYPE parent;
		uint16_t height = 1;
		KEY_VALUE_PAIR value;

#pragma endregion

	};

	/**
	 * @brief An AVL-balanced binary search tree with optional parent links in its nodes.
	 *
	 * @tparam CONTAINER_POLICY Storage policy for tree nodes.
	 * @tparam KEY_VALUE_PAIR Key/value type; its destructor must not throw.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, concepts::KeyValuePair KEY_VALUE_PAIR>
		requires std::is_nothrow_destructible_v<KEY_VALUE_PAIR>
	class AVLTree : public BinaryTree<CONTAINER_POLICY, AVLTreeNode<KEY_VALUE_PAIR, typename CONTAINER_POLICY::INDEX>> {
	public:

#pragma region Definitions

		using Base = BinaryTree<CONTAINER_POLICY, AVLTreeNode<KEY_VALUE_PAIR, typename CONTAINER_POLICY::INDEX>>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;

		using KEY = KEY_VALUE_PAIR::KEY;
		using VALUE = KEY_VALUE_PAIR::VALUE;

		constexpr static INDEX invalid_index = Base::invalid_index;
		constexpr static bool is_nothrow_key_comparable = requires(const KEY& left, const KEY& right) {
			{ left == right } noexcept -> std::convertible_to<bool>;
			{ left < right } noexcept -> std::convertible_to<bool>;
			{ left > right } noexcept -> std::convertible_to<bool>;
			{ left <= right } noexcept -> std::convertible_to<bool>;
		};
		constexpr static bool is_nothrow_parent_lookup = [] {
			if constexpr (concepts::ParentedAVLTreeNode<T>)
				return true;
			else
				return is_nothrow_key_comparable;
		}();

#pragma endregion

	protected:

#pragma region Methods

#pragma region Helpers

		constexpr void replace_child(const INDEX parent, const INDEX oldChild, const INDEX newChild) noexcept {
			if (parent == invalid_index)
				Base::set_root(newChild);
			else if (Base::get(parent).left == oldChild)
				Base::get(parent).left = newChild;
			else
				Base::get(parent).right = newChild;

			if (newChild != invalid_index)
				Base::get(newChild).parent = parent;
		}

#pragma endregion

#pragma region Rebalancing

		[[nodiscard]] constexpr int32_t balance_factor(const INDEX index) const noexcept {
			const T& node = Base::get(index);
			return static_cast<int32_t>(height_of(node.left)) - static_cast<int32_t>(height_of(node.right));
		}

		[[nodiscard]] constexpr INDEX rebalance(const INDEX index) noexcept {
			update_height(index);

			T& node = Base::get(index);
			const int32_t balance = balance_factor(index);
			if (balance > 1) {
				if (const INDEX left_index = node.left; balance_factor(left_index) < 0)
					node.left = rotate_left(left_index);

				return rotate_right(index);
			}
			if (balance < -1) {
				if (const INDEX right_index = node.right; balance_factor(right_index) > 0)
					node.right = rotate_right(right_index);

				return rotate_left(index);
			}

			return index;
		}

		constexpr void rebalance_upward(INDEX index) noexcept {
			if constexpr (concepts::ParentedAVLTreeNode<T>) {
				while (index != invalid_index)
					index = parent_of(rebalance(index));
			}
			else {
				while (index != invalid_index) {
					const INDEX parent = parent_of(index);
					const INDEX newRoot = rebalance(index);

					if (parent == invalid_index)
						Base::set_root(newRoot);
					else if (Base::get(parent).left == index)
						Base::get(parent).left = newRoot;
					else
						Base::get(parent).right = newRoot;

					index = parent;
				}
			}
		}

#pragma endregion

#pragma region Rotation

		constexpr void update_height(const INDEX index) noexcept {
			T& node = Base::get(index);
			const uint16_t left_height = height_of(node.left);
			const uint16_t right_height = height_of(node.right);
			node.height = 1 + (left_height > right_height ? left_height : right_height);
		}

		[[nodiscard]] constexpr INDEX rotate_left(const INDEX index) noexcept {
			if constexpr (concepts::ParentedAVLTreeNode<T>) {
				T& node = Base::get(index);
				const INDEX parent = node.parent;
				const INDEX rightIndex = node.right;

				const INDEX rightLeftIndex = Base::get(rightIndex).left;

				replace_child(parent, index, rightIndex);

				Base::get(rightIndex).left = index;
				node.parent = rightIndex;
				node.right = rightLeftIndex;

				if (rightLeftIndex != invalid_index)
					Base::get(rightLeftIndex).parent = index;

				update_height(index);
				update_height(rightIndex);

				return rightIndex;
			}
			else {
				T& node = Base::get(index);
				const INDEX rightIndex = node.right;

				T& rightNode = Base::get(rightIndex);
				const INDEX rightLeftIndex = rightNode.left;

				rightNode.left = index;
				node.right = rightLeftIndex;

				update_height(index);
				update_height(rightIndex);

				return rightIndex;
			}
		}

		[[nodiscard]] constexpr INDEX rotate_right(const INDEX index) noexcept {
			if constexpr (concepts::ParentedAVLTreeNode<T>) {
				T& node = Base::get(index);
				const INDEX parent = node.parent;
				const INDEX leftIndex = node.left;

				const INDEX leftRightIndex = Base::get(leftIndex).right;

				replace_child(parent, index, leftIndex);

				Base::get(leftIndex).right = index;
				node.parent = leftIndex;
				node.left = leftRightIndex;

				if (leftRightIndex != invalid_index)
					Base::get(leftRightIndex).parent = index;

				update_height(index);
				update_height(leftIndex);

				return leftIndex;
			}
			else {
				T& node = Base::get(index);
				const INDEX leftIndex = node.left;

				T& leftNode = Base::get(leftIndex);
				const INDEX leftRightIndex = leftNode.right;

				leftNode.right = index;
				node.left = leftRightIndex;

				update_height(index);
				update_height(leftIndex);

				return leftIndex;
			}
		}

#pragma endregion

#pragma endregion

	public:

#pragma region Constructors & Destructors

		using Base::Base;

#pragma endregion

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr uint16_t get_height() const noexcept {
			return height_of(Base::get_root());
		}

		[[nodiscard]] constexpr uint16_t height_of(const INDEX index) const noexcept {
			return index == invalid_index ? 0 : Base::get(index).height;
		}

		[[nodiscard]] constexpr INDEX parent_of(const INDEX index) const noexcept (is_nothrow_parent_lookup) {
			if constexpr (concepts::ParentedAVLTreeNode<T>)
				return Base::get(index).parent;
			else {
				if (index == Base::get_root() || index == invalid_index)
					return invalid_index;

				const KEY& key = Base::get(index).value.key;
				INDEX current = Base::get_root();
				INDEX parent;
				while (current != invalid_index && current != index) {
					parent = current;
					const T& node = Base::get(current);
					current = key < node.value.key ? node.left : node.right;
				}

				return current == index ? parent : invalid_index;
			}
		}

#pragma endregion

#pragma region Add & Remove

		[[nodiscard]] constexpr INDEX add(const KEY_VALUE_PAIR& keyValuePair)
			noexcept (is_nothrow_key_comparable && noexcept(Base::allocate(keyValuePair)))
		{
			INDEX current = Base::get_root();
			INDEX parent = invalid_index;

			while (current != invalid_index) {
				parent = current;
				const T& node = Base::get(current);
				current = keyValuePair.key < node.value.key ? node.left : node.right;
			}

			const INDEX newIndex = Base::allocate(keyValuePair);
			Base::get(newIndex).height = 1;

			if (parent == invalid_index)
				Base::set_root(newIndex);
			else if (Base::get(newIndex).value.key < Base::get(parent).value.key)
				Base::get(parent).left = newIndex;
			else
				Base::get(parent).right = newIndex;

			rebalance_upward(parent);

			return newIndex;
		}

		[[nodiscard]] constexpr INDEX add(KEY_VALUE_PAIR&& keyValuePair)
			noexcept (is_nothrow_key_comparable && noexcept(Base::allocate(std::move(keyValuePair))))
		{
			INDEX current = Base::get_root();
			INDEX parent = invalid_index;

			while (current != invalid_index) {
				parent = current;
				const T& node = Base::get(current);
				current = keyValuePair.key < node.value.key ? node.left : node.right;
			}

			const INDEX newIndex = Base::allocate(std::move(keyValuePair));
			Base::get(newIndex).height = 1;

			if (parent == invalid_index)
				Base::set_root(newIndex);
			else if (Base::get(newIndex).value.key < Base::get(parent).value.key)
				Base::get(parent).left = newIndex;
			else
				Base::get(parent).right = newIndex;

			rebalance_upward(parent);

			return newIndex;
		}

		constexpr void remove(INDEX index)
			noexcept (is_nothrow_parent_lookup && std::is_nothrow_destructible_v<T>)
		{
			T& node = Base::get(index);

			const INDEX parent = parent_of(index);
			const INDEX left = node.left;
			const INDEX right = node.right;

			if (left == invalid_index || right == invalid_index) { // <= 1
				replace_child(parent, index, left & right);
				Base::deallocate(index);

				rebalance_upward(parent);

				return;
			}

			const INDEX successor = right;
			while (Base::get(successor).left != invalid_index)
				successor = Base::get(successor).left;

			T& successorNode = Base::get(successor);
			INDEX rebalance_start;

			if (successorNode.parent != index) {
				rebalance_start = successorNode.parent;
				replace_child(rebalance_start, successor, successorNode.right);
				successorNode.right = right;

				Base::get(right).parent = successor;
			}
			else
				rebalance_start = successor;

			replace_child(parent, index, successor);

			successorNode.left = left;
			Base::get(left).parent = successor;

			Base::deallocate(index);

			rebalance_upward(rebalance_start);
		}

#pragma endregion

#pragma region Find

		[[nodiscard]] constexpr INDEX ceiling(const KEY& key) const noexcept (is_nothrow_key_comparable) {
			return ceiling(key, Base::get_root());
		}

		[[nodiscard]] constexpr INDEX ceiling(const KEY& key, INDEX rootIndex) const noexcept (is_nothrow_key_comparable) {
			INDEX candidate = rootIndex;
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

		[[nodiscard]] constexpr INDEX find(const KEY& key) const noexcept (is_nothrow_key_comparable) {
			return find(key, Base::get_root());
		}

		[[nodiscard]] constexpr INDEX find(const KEY& key, INDEX rootIndex) const noexcept (is_nothrow_key_comparable) {
			while (rootIndex != invalid_index) {
				const T& node = Base::get(rootIndex);
				if (node.value.key == key)
					return rootIndex;
				rootIndex = (node.value.key > key) ? node.left : node.right;
			}

			return invalid_index;
		}

		[[nodiscard]] constexpr INDEX find_parent_for(const KEY& key) const noexcept (is_nothrow_key_comparable) {
			return find_parent_for(key, Base::get_root());
		}

		[[nodiscard]] constexpr INDEX find_parent_for(const KEY& key, INDEX rootIndex) const noexcept (is_nothrow_key_comparable) {
			INDEX parentIndex = invalid_index;
			while (rootIndex != invalid_index) {
				const T& node = Base::get(rootIndex);
				parentIndex = rootIndex;
				if (key <= node.value.key)
					rootIndex = node.left;
				else
					rootIndex = node.right;
			}

			return parentIndex;
		}

		[[nodiscard]] constexpr INDEX floor(const KEY& key) const noexcept (is_nothrow_key_comparable) {
			return floor(key, Base::get_root());
		}

		[[nodiscard]] constexpr INDEX floor(const KEY& key, INDEX rootIndex) const noexcept (is_nothrow_key_comparable) {
			INDEX candidateIndex = rootIndex;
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

#pragma endregion

#pragma region Extract Minimum, Insert, & Upsert

		[[nodiscard]] constexpr INDEX extract_minimum(const INDEX index, INDEX& extractedIndex) noexcept {
			INDEX parent = invalid_index;

			while (Base::get(index).left != invalid_index) {
				parent = index;
				index = Base::get(index).left;
			}

			extractedIndex = index;

			const T& node = Base::get(index);
			const INDEX replacement = node.right;

			if (parent != invalid_index)
				Base::get(parent).left = replacement;

			node.left = invalid_index;
			node.right = invalid_index;

			return replacement;
		}

		[[nodiscard]] constexpr INDEX insert(const KEY_VALUE_PAIR& keyValuePair) {
			return add(keyValuePair);
		}

		[[nodiscard]] constexpr INDEX insert(KEY_VALUE_PAIR&& keyValuePair) {
			return add(std::move(keyValuePair));
		}

		[[nodiscard]] constexpr INDEX upsert(const KEY_VALUE_PAIR& keyValuePair) {
			const INDEX existing_index = find(keyValuePair.key);
			if (existing_index != invalid_index) {
				Base::get(existing_index).value = keyValuePair;
				return existing_index;
			}

			return add(keyValuePair);
		}

		[[nodiscard]] constexpr INDEX upsert(KEY_VALUE_PAIR&& keyValuePair) {
			const INDEX existing_index = find(keyValuePair.key);
			if (existing_index != invalid_index) {
				Base::get(existing_index).value = std::move(keyValuePair);
				return existing_index;
			}

			return add(std::move(keyValuePair));
		}

#pragma endregion

#pragma region Testing

		[[nodiscard]] static bool run_tests()
			requires (Base::is_dynamic && is_nothrow_key_comparable
				&& std::is_nothrow_destructible_v<KEY_VALUE_PAIR>
				&& requires { KEY{ 1 }; VALUE{ 1 }; })
		{
			AVLTree tree(16);
			[[maybe_unused]] const INDEX first = tree.add(KEY_VALUE_PAIR{ KEY{ 1 }, VALUE{ 10 } });
			[[maybe_unused]] const INDEX third = tree.insert(KEY_VALUE_PAIR{ KEY{ 3 }, VALUE{ 30 } });
			[[maybe_unused]] const INDEX second = tree.add(KEY_VALUE_PAIR{ KEY{ 2 }, VALUE{ 20 } });
			[[maybe_unused]] const INDEX fifth = tree.add(KEY_VALUE_PAIR{ KEY{ 5 }, VALUE{ 50 } });
			[[maybe_unused]] const INDEX fourth = tree.add(KEY_VALUE_PAIR{ KEY{ 4 }, VALUE{ 40 } });
			[[maybe_unused]] const INDEX sixth = tree.add(KEY_VALUE_PAIR{ KEY{ 6 }, VALUE{ 60 } });
			if (tree.get_size() != 6 || tree.get(tree.get_root()).value.key != KEY{ 4 } || tree.get_height() > 3
				|| tree.find(KEY{ 4 }) != fourth || tree.find(KEY{ 7 }) != invalid_index
				|| tree.floor(KEY{ 4 }) != fourth || tree.ceiling(KEY{ 4 }) != fourth)
				return false;

			const INDEX updated = tree.upsert(KEY_VALUE_PAIR{ KEY{ 4 }, VALUE{ 44 } });
			if (updated != fourth || tree.get(updated).value.value != VALUE{ 44 })
				return false;
			return tree.get_height() <= 3;
		}

#pragma endregion

#pragma endregion

	};

}