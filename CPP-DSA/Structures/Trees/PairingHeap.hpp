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

        [[nodiscard]] constexpr bool can_merge(const INDEX a, const INDEX b) const noexcept {
            return (a & b) != invalid_index;
        }

        [[nodiscard]] constexpr INDEX merge(const INDEX a, const INDEX b) noexcept {
            if (a == invalid_index)
                return b;
            if (b == invalid_index)
                return a;

            if (nodes[b].key < nodes[a].key)
                Algorithms::swap(a, b);
            nodes[b].prev = a;
            auto& child = nodes[a].child;
            nodes[b].next = child;
            if (child != invalid_index)
                nodes[child].prev = b;
            child = b;
            return a;
        }

        constexpr void detach(const INDEX v) noexcept {
            const INDEX p = nodes[v].prev;
            const INDEX n = nodes[v].next;
            if (nodes[p].child == v)
                nodes[p].child = n;
            else
                nodes[p].next = n;
            if (n != invalid_index)
                nodes[n].prev = p;
            nodes[v].next = nodes[v].prev = invalid_index;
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
                nodes[a].prev = nodes[a].next = invalid_index;
                if (b != invalid_index)
                    nodes[b].prev = nodes[b].next = invalid_index;
                const INDEX m = merge(a, b);
                nodes[m].prev = tail;
                tail = m;
            }

            INDEX acc = invalid_index;
            while (tail != invalid_index) {
                const INDEX previousRoot = nodes[tail].prev;
                nodes[tail].prev = invalid_index;
                acc = merge(acc, tail);
                tail = previousRoot;
            }

            return acc;
        }

#pragma endregion

    public:

#pragma region Constructors

        constexpr explicit ArenaPairingHeap(const INDEX num_vertices) noexcept : nodes(num_vertices) {}

#pragma endregion

#pragma region Methods

#pragma region Checks

        [[nodiscard]] constexpr bool is_empty() const noexcept { return root == invalid_index; }

#pragma endregion

        [[nodiscard]] constexpr INDEX pop_minimum() noexcept {
            const INDEX minV = root;
            const INDEX firstChild = nodes[minV].child;
            nodes[minV].in_heap = false;
            nodes[minV].child = invalid_index;
            root = merge_pairs(firstChild);
            return minV;
        }

        constexpr void push_or_decrease(const INDEX v, const KEY d) noexcept {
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

#pragma endregion

    };

}