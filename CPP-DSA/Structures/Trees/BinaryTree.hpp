#pragma once

#include "../../Algorithms/Math/Aggregation.hpp"
#include "General/Collection.hpp"

#include <functional>
#include <utility>

namespace DSA {

	namespace concepts {

		template <typename T>
		concept BinaryTreeNode = requires(T t) {

			typename T::NODE_REFERENCE_TYPE;

			{ t.left } -> std::same_as<typename T::NODE_REFERENCE_TYPE&>;
			{ t.right } -> std::same_as<typename T::NODE_REFERENCE_TYPE&>;

		};

		template <typename T>
		concept BinaryTreeValueNode = BinaryTreeNode<T> && requires(T t) {

			typename T::T;

			{ t.value } -> std::same_as<typename T::T&>;

		};

	}

	template <std::unsigned_integral NODE_REFERENCE_TYPE_ = uint32_t>
	struct BinaryTreeNode {

		using NODE_REFERENCE_TYPE = NODE_REFERENCE_TYPE_;

#pragma region Properties

		NODE_REFERENCE_TYPE left;
		NODE_REFERENCE_TYPE right;

#pragma endregion

	};

	template <typename T_, std::unsigned_integral NODE_REFERENCE_TYPE = uint32_t>
	struct BinaryTreeValueNode : BinaryTreeNode<NODE_REFERENCE_TYPE> {

		using T = T_;

#pragma region Properties

		T value;

#pragma endregion

	};

	struct BinaryTreeDerivation : CollectionDerivation {

		constexpr static bool is_offset = true;
		constexpr static bool is_sparse = true;

	};

	/**
	 * @brief An indexed binary tree with reusable slots and recursive traversal helpers.
	 *
	 * @tparam CONTAINER_POLICY Storage policy for tree nodes.
	 * @tparam TREE_NODE Node type; its destructor must not throw.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, concepts::BinaryTreeNode TREE_NODE = BinaryTreeNode<typename CONTAINER_POLICY::INDEX>>
		requires std::is_nothrow_destructible_v<TREE_NODE>
	class BinaryTree : public Collection<CONTAINER_POLICY, TREE_NODE, BinaryTreeDerivation> {
	public:

#pragma region Definitions

		using Base = Collection<CONTAINER_POLICY, TREE_NODE, BinaryTreeDerivation>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;

		using Self = BinaryTree;

		constexpr static bool is_dynamic = Base::is_dynamic;

		constexpr static INDEX invalid_index = Base::invalid_index;

#pragma endregion

	protected:

#pragma region Properties

		INDEX root = invalid_index;
		INDEX free_root = invalid_index;
		INDEX allocated_top = 0;

#pragma endregion

#pragma region Methods

#pragma region Allocate & Deallocate

		[[nodiscard]] constexpr bool can_allocate(const INDEX count = 1) const noexcept {
			return Base::can_add(count);
		}

		[[nodiscard]] constexpr INDEX allocate() noexcept {
			require(Base::can_add());
			INDEX index = free_root;
			if (index != invalid_index)
				free_root = right_of(index);
			else
				index = allocated_top++;

			++Base::size;

			return index;
		}

		template <typename... ARGUMENTS>
		[[nodiscard]] constexpr INDEX allocate(ARGUMENTS&&... arguments)
			noexcept (std::is_nothrow_constructible_v<typename T::T, ARGUMENTS&&...>)
			requires concepts::BinaryTreeValueNode<T>
		{
			require(Base::can_add());
			INDEX index = free_root;
			if (index != invalid_index) {
				T& node = Base::get(index);
				construct_at(&node.value, std::forward<ARGUMENTS>(arguments)...);
				free_root = node.right;
				node.left = invalid_index;
				node.right = invalid_index;
			}
			else {
				T& node = Base::get(allocated_top);
				construct_at(&node.value, std::forward<ARGUMENTS>(arguments)...);
				index = allocated_top++;
				node.left = invalid_index;
				node.right = invalid_index;
			}

			++Base::size;

			return index;
		}

		[[nodiscard]] constexpr bool can_deallocate(const INDEX count = 1) const noexcept {
			return Base::can_remove(count);
		}

		constexpr void deallocate(const INDEX index) noexcept {
			require(Base::can_remove());
			require(index < allocated_top);
			// TODO: require iterator
			//for (INDEX freeIndex = free_root; freeIndex != invalid_index; freeIndex = right_of(freeIndex))
			//	require(freeIndex != index);
			T& node = Base::get(index);
			if constexpr (concepts::BinaryTreeValueNode<T>)
				destroy_at(&node.value);
			node.right = free_root;
			free_root = index;
			--Base::size;
		}

#pragma endregion

#pragma region Resize

		template <ResizeOperation RESIZE_OPERATION = ResizeOperation::UNKNOWN, bool IS_DENSE = true>
		constexpr void helper_resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			if constexpr (std::is_trivially_copyable_v<T> && IS_DENSE) {
				Base::template resize_from_size<RESIZE_OPERATION>(newCapacity, get_allocated_top());
				return;
			}

			T* const newData = ALLOCATOR::allocate(newCapacity);
			T* const oldData = Base::get_data();
			const INDEX targetSize = Base::get_target_size();

			if constexpr (std::is_nothrow_move_constructible_v<T>) {
				INDEX count = targetSize;
				if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK) {
					pre_order([count, newData](const INDEX index) -> bool {
						if (count == 0)
							return false;
						reconstruct_at(newData + index, Base::get(index));
						--count;
						return true;
					}, root);
				}
				else {
					pre_order([newData](INDEX index) {
						reconstruct_at(newData + index, Base::get(index));
					}, root);
				}
			}
			else {
				INDEX count = targetSize;
				if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK) {
					try {
						pre_order([count, newData](INDEX index) -> bool {
							if (count == 0)
								return false;
							move_construct_at(newData + index, Base::get(index));
							--count;
							return true;
						}, root);
					}
					catch (...) {
						post_order([count, newData, targetSize](INDEX index) -> bool {
							if (count == targetSize)
								return false;
							destroy_at(newData + index);
							++count;
							return true;
						}, root);

						ALLOCATOR::deallocate(newData);
						throw;
					}
				}
				else {
					try {
						pre_order([newData](INDEX index) {
							move_construct_at(newData + index, Base::get(index));
						}, root);
					}
					catch (...) {
						post_order([newData](INDEX index) {
							destroy_at(newData + index);
						}, root);

						ALLOCATOR::deallocate(newData);
						throw;
					}
				}

				if constexpr (!std::is_trivially_destructible_v<T>) {
					post_order([oldData](INDEX index) {
						destroy_at(oldData + index);
					}, root);
				}
			}

			ALLOCATOR::deallocate(oldData);

			Base::set_capacity(newCapacity);
			Base::set_data(newData);
			if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK)
				Base::set_size(targetSize);
		}

#pragma endregion

#pragma endregion

	public:

#pragma region Constructors & Destructors

		using Base::Base;

		~BinaryTree() noexcept = default;

		constexpr ~BinaryTree() noexcept
			requires (!std::is_trivially_destructible_v<T>)
		{
			destroy();
		}

		constexpr void destroy() noexcept {
			if constexpr (!std::is_trivially_destructible_v<T>) {
				post_order([this](const INDEX index) {
					destroy_at(Base::get_data() + index);
				}, root);
			}
			/*
			while (root != invalid_index) {
				T& node = Base::get(root);
				if (node.left != invalid_index) {
					INDEX left_index = node.left;
					T& left = Base::get(left_index);
					node.left = left.right;
					left.right = root;
					root = left_index;
				}
				else {
					INDEX index = root;
					root = node.right;
					deallocate(index);
					//destroy_at(Base::get_data() + root);
					//root = node.right;
				}
			}
			*/
		}

#pragma endregion

#pragma region Methods

#pragma region Checks

		[[nodiscard]] constexpr bool can_insert(const INDEX count = 1) const noexcept {
			return can_allocate(count);
		}

		[[nodiscard]] constexpr bool can_upsert(const INDEX count = 1) const noexcept {
			return can_allocate(count);
		}

		[[nodiscard]] constexpr bool has_free_root() const noexcept {
			return root != invalid_index;
		}

		[[nodiscard]] constexpr bool has_root() const noexcept {
			return root != invalid_index;
		}

#pragma endregion

#pragma region Getters

		[[nodiscard]] constexpr INDEX get_root() const noexcept {
			return root;
		}

		[[nodiscard]] constexpr INDEX get_free_root() const noexcept {
			return free_root;
		}

		[[nodiscard]] constexpr INDEX get_allocated_top() const noexcept {
			return allocated_top;
		}

		[[nodiscard]] constexpr INDEX left_of(const INDEX index) const noexcept {
			return Base::get(index).left;
		}

		[[nodiscard]] constexpr INDEX right_of(const INDEX index) const noexcept {
			return Base::get(index).right;
		}

		[[nodiscard]] constexpr auto value_of(const INDEX index) const noexcept
			requires concepts::BinaryTreeValueNode<T>
		{
			return Base::get(index).value;
		}

#pragma endregion

#pragma region Memory Management

		constexpr void double_capacity()
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Base::get_capacity() << 1);
		}

		constexpr void empty() noexcept {
			destroy();
			Base::set_size(0);
			root = invalid_index;
			free_root = invalid_index;
			allocated_top = 0;
		}

		constexpr void expand(const float ratio = 1.5)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Math::ceiling(Base::get_capacity() * ratio));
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
			if (newCapacity > Base::get_capacity())
				grow(newCapacity);
		}

		constexpr void resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			if (newCapacity > capacity)
				grow(newCapacity);
			else if (newCapacity < capacity)
				shrink(newCapacity);
		}

		constexpr void shrink(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			helper_resize<ResizeOperation::SHRINK>(newCapacity);
		}

#pragma endregion

#pragma region Setters

		constexpr void set_allocated_top(const INDEX newAllocatedTop) noexcept {
			allocated_top = newAllocatedTop;
		}

		constexpr void set_root(const INDEX newRoot) noexcept {
			root = newRoot;
		}

		constexpr void set_free_root(const INDEX newFreeRoot) noexcept {
			free_root = newFreeRoot;
		}

#pragma endregion

#pragma region Traversal

		// TODO: iterative variants

		template <std::invocable<INDEX> OPERATION>
		constexpr void in_order(OPERATION& operation, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<OPERATION&, INDEX>)
		{
			if (index == invalid_index)
				return;

			T& node = Base::get(index);
			const INDEX rightIndex = node.right;

			in_order(operation, node.left);
			std::invoke(operation, index);
			in_order(operation, rightIndex);
		}

		template <std::predicate<INDEX> PREDICATE>
		constexpr bool in_order(PREDICATE& predicate, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<PREDICATE&, INDEX>)
		{
			if (index == invalid_index)
				return true;

			T& node = Base::get(index);
			const INDEX rightIndex = node.right;

			if (!in_order(predicate, node.left))
				return false;
			if (!std::invoke(predicate, index))
				return false;

			return in_order(predicate, rightIndex);
		}

		template <std::invocable<INDEX> OPERATION>
		constexpr void post_order(OPERATION& operation, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<OPERATION&, INDEX>)
		{
			if (index == invalid_index)
				return;

			T& node = Base::get(index);

			post_order(operation, node.left);
			post_order(operation, node.right);
			std::invoke(operation, index);
		}

		template <std::predicate<INDEX> PREDICATE>
		constexpr bool post_order(PREDICATE& predicate, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<PREDICATE&, INDEX>)
		{
			if (index == invalid_index)
				return true;

			T& node = Base::get(index);

			if (!post_order(predicate, node.left))
				return false;
			if (!post_order(predicate, node.right))
				return false;

			return std::invoke(predicate, index);
		}

		template <std::invocable<INDEX> OPERATION>
		constexpr void pre_order(OPERATION& operation, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<OPERATION&, INDEX>)
		{
			if (index == invalid_index)
				return;

			T& node = Base::get(index);
			const INDEX leftIndex = node.left;
			const INDEX rightIndex = node.right;

			std::invoke(operation, index);
			pre_order(operation, leftIndex);
			pre_order(operation, rightIndex);
		}

		template <std::predicate<INDEX> PREDICATE>
		constexpr bool pre_order(PREDICATE& predicate, const INDEX index)
			noexcept (std::is_nothrow_invocable_v<PREDICATE&, INDEX>)
		{
			if (index == invalid_index)
				return true;

			T& node = Base::get(index);
			const INDEX leftIndex = node.left;
			const INDEX rightIndex = node.right;

			if (!std::invoke(predicate, index))
				return false;
			if (!pre_order(predicate, leftIndex))
				return false;

			return pre_order(predicate, rightIndex);
		}

		template <typename VALUE = typename T::T>
		[[nodiscard]] static bool run_tests()
			requires (is_dynamic && concepts::BinaryTreeValueNode<T>
				&& std::is_nothrow_destructible_v<VALUE>
				&& requires { VALUE{ 1 }; { VALUE{ 1 } == VALUE{ 1 } } -> std::convertible_to<bool>; })
		{
			BinaryTree tree(8);
			const INDEX root = tree.allocate(VALUE{ 2 });
			const INDEX left = tree.allocate(VALUE{ 1 });
			const INDEX right = tree.allocate(VALUE{ 3 });
			tree.get(root).left = left;
			tree.get(root).right = right;
			tree.set_root(root);

			INDEX traversal[3]{};
			INDEX count = 0;
			auto preorder = [&](const INDEX index) { traversal[count++] = index; };
			tree.pre_order(preorder, root);
			if (count != 3 || traversal[0] != root || traversal[1] != left || traversal[2] != right)
				return false;

			count = 0;
			auto inorder = [&](const INDEX index) { traversal[count++] = index; };
			tree.in_order(inorder, root);
			if (count != 3 || traversal[0] != left || traversal[1] != root || traversal[2] != right)
				return false;

			count = 0;
			auto postorder = [&](const INDEX index) { traversal[count++] = index; };
			tree.post_order(postorder, root);
			if (count != 3 || traversal[0] != left || traversal[1] != right || traversal[2] != root)
				return false;

			tree.get(root).left = invalid_index;
			tree.deallocate(left);
			const INDEX reused = tree.allocate(VALUE{ 4 });
			if (reused != left || tree.value_of(reused) != VALUE{ 4 })
				return false;
			tree.get(root).left = reused;
			tree.empty();
			return tree.is_empty() && tree.get_root() == invalid_index
				&& tree.get_free_root() == invalid_index && tree.get_allocated_top() == 0;
		}

#pragma endregion

#pragma endregion

	};

}