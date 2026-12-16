#pragma once

#include "swap.hpp"
#include "Lists/Stack.hpp"

namespace DSA {

    template <concepts::ContainerPolicy CONTAINER_POLICY, typename KEY = uint64_t>
    class ArenaPairingHeap { // TODO
    public:

#pragma region Definitions

        using INDEX = CONTAINER_POLICY::INDEX;

        constexpr static INDEX invalid_index = CONTAINER_POLICY::invalid_index;

        struct Node {

            KEY key{};
            INDEX child = invalid_index;
            INDEX next = invalid_index;
            INDEX previous = invalid_index;
            bool in_heap = false; // bitset in heap instead?

        };

#pragma endregion

    protected:

#pragma region Properties

        Stack<CONTAINER_POLICY, Node> nodes;
        INDEX root = invalid_index;

#pragma endregion

#pragma region Methods

        [[nodiscard]] constexpr bool can_merge(const INDEX rootIndex, const INDEX childIndex) const noexcept {
            return (rootIndex & childIndex) != invalid_index;
        }

        [[nodiscard]] constexpr INDEX merge(INDEX rootIndex, INDEX childIndex) noexcept {
            if (rootIndex == invalid_index)
                return childIndex;
            if (childIndex == invalid_index)
                return rootIndex;

            if (nodes[childIndex].key < nodes[rootIndex].key)
                Algorithms::swap(rootIndex, childIndex);
            nodes[childIndex].previous = rootIndex;
            auto& child = nodes[rootIndex].child;
            nodes[childIndex].next = child;
            if (child != invalid_index)
                nodes[child].previous = childIndex;
            child = childIndex;
            return rootIndex;
        }

        constexpr void detach(const INDEX v) noexcept {
            const INDEX p = nodes[v].previous;
            const INDEX n = nodes[v].next;
            if (nodes[p].child == v)
                nodes[p].child = n;
            else
                nodes[p].next = n;
            if (n != invalid_index)
                nodes[n].previous = p;
            nodes[v].next = nodes[v].previous = invalid_index;
        }

        [[nodiscard]] constexpr INDEX merge_pairs(const INDEX first) noexcept {
            if (first == invalid_index)
                return invalid_index;

            INDEX tail = invalid_index;

            INDEX index = first;
            while (index != invalid_index) {
                const INDEX a = index;
                const INDEX b = nodes[a].next;
                index = (b != invalid_index) ? nodes[b].next : invalid_index;
                nodes[a].previous = nodes[a].next = invalid_index;
                if (b != invalid_index)
                    nodes[b].previous = nodes[b].next = invalid_index;
                const INDEX m = merge(a, b);
                nodes[m].previous = tail;
                tail = m;
            }

            INDEX acc = invalid_index;
            while (tail != invalid_index) {
                const INDEX previousRoot = nodes[tail].previous;
                nodes[tail].previous = invalid_index;
                acc = merge(acc, tail);
                tail = previousRoot;
            }

            return acc;
        }

#pragma endregion

    public:

#pragma region Constructors

        constexpr explicit ArenaPairingHeap(const INDEX num_vertices)
            noexcept (std::is_nothrow_default_constructible_v<Node>)
        : nodes(num_vertices, Node{}) {}

#pragma endregion

#pragma region Methods

#pragma region Checks

        [[nodiscard]] constexpr bool is_empty() const noexcept { return root == invalid_index; }

#pragma endregion

        [[nodiscard]] constexpr INDEX pop_minimum() noexcept {
            require(!is_empty());
            const INDEX minV = root;
            const INDEX firstChild = nodes[minV].child;
            nodes[minV].in_heap = false;
            nodes[minV].child = invalid_index;
            root = merge_pairs(firstChild);
            return minV;
        }

        constexpr void push_or_decrease(const INDEX v, const KEY d) noexcept {
            require(v < nodes.get_size());
            if (!nodes[v].in_heap) {
                nodes[v] = { d, invalid_index, invalid_index, invalid_index, true };
                root = merge(root, v);
            } else if (d < nodes[v].key) {
                nodes[v].key = d;
                if (v != root) {
                    detach(v);
                    root = merge(root, v);
                }
            }
        }

#pragma region Testing

        [[nodiscard]] static bool run_tests()
            requires std::is_integral_v<KEY>
        {
            ArenaPairingHeap heap(8);
            heap.push_or_decrease(0, 9);
            heap.push_or_decrease(1, 4);
            heap.push_or_decrease(2, 7);
            heap.push_or_decrease(3, 3);
            heap.push_or_decrease(1, 8);
            if (heap.pop_minimum() != 3)
                return false;

            heap.push_or_decrease(0, 2);
            if (heap.pop_minimum() != 0 || heap.pop_minimum() != 1 || heap.pop_minimum() != 2)
                return false;
            return heap.is_empty();
        }

#pragma endregion

#pragma endregion

    };

}