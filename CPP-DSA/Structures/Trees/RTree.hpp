#pragma once

#include "swap.hpp"
#include "Lists/Stack.hpp"
#include "../Miscellaneous/Bounds2.hpp"
#include "../Miscellaneous/Bounds3.hpp"

#include <optional>
#include <utility>

namespace DSA {

    /**
     * @brief An arena-allocated R-tree with quadratic splitting and fat-AABB updates.
     *
     * @tparam CONTAINER_POLICY Storage policy used by internal node stacks.
     * @tparam PAYLOAD Payload type; its destructor must not throw.
     * @tparam SCALAR Floating-point coordinate type.
     * @tparam MAX_ENTRIES Maximum number of entries per node.
     * @tparam DIMENSIONS Supported dimension count, either two or three.
     */
    template <concepts::ContainerPolicy CONTAINER_POLICY, typename PAYLOAD, typename SCALAR = float, size_t MAX_ENTRIES = 8, size_t DIMENSIONS = 2>
        requires std::is_nothrow_destructible_v<PAYLOAD>
    class RTree { // TODO: work in progress

        // TODO: noexcept?
        // TODO: constexpr?

        static_assert(MAX_ENTRIES >= 4, "MaxEntries must be at least 4");
        static_assert(MAX_ENTRIES < std::numeric_limits<uint16_t>::max(), "MaxEntries must fit in the node entry count");
        static_assert(DIMENSIONS == 2 || DIMENSIONS == 3, "RTree supports only 2D and 3D bounds");
        static_assert(std::is_floating_point_v<SCALAR>, "RTree requires a floating-point scalar type");
        constexpr static size_t MinEntries = MAX_ENTRIES / 2;

    public:

#pragma region Definitions

        using Bounds = std::conditional_t<DIMENSIONS == 2, Bounds2<SCALAR>, Bounds3<SCALAR>>;
        using Vector = std::conditional_t<DIMENSIONS == 2, Vector2<SCALAR>, Vector3<SCALAR>>;
        using NodeIndex = uint32_t;
        using EntryHandle = uint64_t; // Packed: (node_idx << 32) | slot_idx
        constexpr static size_t Dim = DIMENSIONS;
        constexpr static NodeIndex kNullNode = std::numeric_limits<NodeIndex>::max();
        constexpr static EntryHandle kNullHandle = std::numeric_limits<EntryHandle>::max();

        struct Entry {

            Bounds box{};
            NodeIndex child = kNullNode;
            std::optional<PAYLOAD> payload;
            EntryHandle* back_ref = nullptr; // Optional pointer to keep external handle updated on splits/moves

        };

        struct Node {

            Bounds bounds = empty_box();
            NodeIndex parent = kNullNode;
            uint16_t count = 0;
            bool is_leaf = true;
            std::array<Entry, MAX_ENTRIES + 1> entries{}; // +1 slot avoids temporary overflow buffer during split

        };

#pragma endregion

    protected:

#pragma region Properties
        
        Stack<CONTAINER_POLICY, Node> nodes;
        Stack<CONTAINER_POLICY, NodeIndex> free_stack;
        NodeIndex root = kNullNode;
        size_t size = 0;
        SCALAR fat_margin;

#pragma endregion

#pragma region Methods

        [[nodiscard]] constexpr static Bounds empty_box() noexcept {
            return Bounds{ .minimums = Vector::maximum(), .maximums = Vector::minimum() };
        }

        [[nodiscard]] constexpr static SCALAR component(const Vector& vector, const size_t index) noexcept {
            if (index == 0)
                return vector.x;
            if (index == 1)
                return vector.y;
            if constexpr (DIMENSIONS == 3)
                return vector.z;
            return SCALAR(0);
        }

        [[nodiscard]] constexpr static Bounds fattened(const Bounds& box, const SCALAR margin) noexcept {
            const Vector extents = Vector::from_scalar(margin);
            return box.expanded_by(Bounds{ .minimums = extents, .maximums = extents });
        }

        [[nodiscard]] constexpr static Bounds expanded_by_extents(const Bounds& box, const Vector& extents) noexcept {
            return box.expanded_by(Bounds{ .minimums = extents, .maximums = extents });
        }

        [[nodiscard]] constexpr static bool contains_box(const Bounds& outer, const Bounds& inner) noexcept {
            return outer.contains(inner.minimums) && outer.contains(inner.maximums);
        }

        [[nodiscard]] constexpr static SCALAR measure(const Bounds& box) noexcept {
            if constexpr (DIMENSIONS == 2)
                return box.area();
            else
                return box.volume();
        }

        [[nodiscard]] constexpr static Bounds expanded_along_motion(const Bounds& box, const Vector& displacement) noexcept {
            const Vector zero = Vector::zero();
            return Bounds{
                .minimums = box.minimums + displacement.minimum_between(zero),
                .maximums = box.maximums + displacement.maximum_between(zero)
            };
        }

#pragma region Allocation & Deallocation

        [[nodiscard]] constexpr NodeIndex allocate(const bool isLeaf) {
            if (!free_stack.is_empty()) {
                const NodeIndex index = free_stack.pop();
                Node& node = nodes[index];
                node.bounds = empty_box();
                node.parent = kNullNode;
                node.count = 0;
                node.is_leaf = isLeaf;
                for (Entry& entry : node.entries) {
                    entry.payload.reset();
                    entry.child = kNullNode;
                    entry.back_ref = nullptr;
                }

                return index;
            }
            if (nodes.get_size() >= kNullNode)
                throw std::length_error("RTree node index capacity exceeded");

            const auto index = static_cast<NodeIndex>(nodes.get_size());
            nodes.emplace(Node{ .is_leaf = isLeaf });
            return index;
        }

        constexpr void deallocate(const NodeIndex index) {
            free_stack.push(index);
        }

#pragma endregion

        template <typename CALLBACK>
        constexpr void traverse_self_pairs(const NodeIndex a_idx, const NodeIndex b_idx, CALLBACK& on_pair) const
            noexcept (noexcept(on_pair(std::declval<PAYLOAD>(), std::declval<PAYLOAD>())))
        {
            const Node& a = nodes[a_idx];
            const Node& b = nodes[b_idx];
            if (a_idx == b_idx) {
                if (a.is_leaf) {
                    for (uint16_t index = 0; index < a.count; ++index)
                        for (uint16_t j = index + 1; j < a.count; ++j)
                            if (a.entries[index].box.overlaps(a.entries[j].box))
                                on_pair(*a.entries[index].payload, *a.entries[j].payload);
                } else {
                    for (uint16_t index = 0; index < a.count; ++index) {
                        traverse_self_pairs(a.entries[index].child, a.entries[index].child, on_pair);
                        for (uint16_t j = index + 1; j < a.count; ++j)
                            if (a.entries[index].box.overlaps(a.entries[j].box))
                                traverse_self_pairs(a.entries[index].child, a.entries[j].child, on_pair);
                    }
                }
                return;
            }

            if (!a.bounds.overlaps(b.bounds))
                return;

            if (a.is_leaf && b.is_leaf) {
                for (uint16_t index = 0; index < a.count; ++index)
                    for (uint16_t j = 0; j < b.count; ++j)
                        if (a.entries[index].box.overlaps(b.entries[j].box))
                            on_pair(*a.entries[index].payload, *b.entries[j].payload);
            } else if (!a.is_leaf && (b.is_leaf || measure(a.bounds) >= measure(b.bounds))) {
                for (uint16_t index = 0; index < a.count; ++index)
                    if (a.entries[index].box.overlaps(b.bounds))
                        traverse_self_pairs(a.entries[index].child, b_idx, on_pair);
            } else {
                for (uint16_t j = 0; j < b.count; ++j)
                    if (a.bounds.overlaps(b.entries[j].box))
                        traverse_self_pairs(a_idx, b.entries[j].child, on_pair);
            }
        }

        constexpr static bool intersect_ray_aabb(
            const Vector& origin,
            const Vector& direction,
            const SCALAR max_t,
            const Bounds& box
        ) noexcept {
            if (max_t < SCALAR(0))
                return false;

            SCALAR tmin = SCALAR(0);
            SCALAR tmax = max_t;
            auto q = [&tmin, &tmax](const SCALAR axisOrigin, const SCALAR axisDirection, const SCALAR axisMinimum, const SCALAR axisMaximum) -> bool {
                if (Math::absolute_value(axisDirection) <= SCALAR(1e-9))
                    return axisOrigin >= axisMinimum && axisOrigin <= axisMaximum;

                SCALAR t1 = (axisMinimum - axisOrigin) / axisDirection;
                SCALAR t2 = (axisMaximum - axisOrigin) / axisDirection;
                if (t1 > t2)
                    Algorithms::swap(t1, t2);

                tmin = Aggregation::maximum(tmin, t1);
                tmax = Aggregation::minimum(tmax, t2);
                return tmin <= tmax;
            };

            if (!q(origin.x, direction.x, box.minimums.x, box.maximums.x))
                return false;
            if (!q(origin.y, direction.y, box.minimums.y, box.maximums.y))
                return false;
            if constexpr (Dim == 3)
                if (!q(origin.z, direction.z, box.minimums.z, box.maximums.z))
                    return false;

            return true;
        }

        template <size_t NumPlanes>
        constexpr static bool overlaps_planes(
            const Bounds& box,
            const std::array<std::array<SCALAR, Dim + 1>, NumPlanes>& planes
        ) noexcept {
            for (const auto& p : planes) {
                // Find positive-most vertex (p-vertex) along plane normal
                if constexpr (Dim == 2) {
                    if ((p.x * (p.x >= SCALAR(0) ? box.maximums.x : box.minimums.x)
                        + p.y * (p.y >= SCALAR(0) ? box.maximums.y : box.minimums.y) + p.y) < SCALAR(0))
                        return false; // Completely outside this half-space
                }
                else {
                    if ((p.x * (p.x >= SCALAR(0) ? box.maximums.x : box.minimums.x)
                        + p.y * (p.y >= SCALAR(0) ? box.maximums.y : box.minimums.y)
                        + p.z * (p.z >= SCALAR(0) ? box.maximums.z : box.minimums.z) + p.z) < SCALAR(0))
                        return false; // Completely outside this half-space
                }
            }
            
            return true;
        }

        constexpr static EntryHandle pack_handle(const NodeIndex node, const uint32_t slot) noexcept {
            return (static_cast<EntryHandle>(node) << 32) | static_cast<EntryHandle>(slot);
        }
        
        constexpr static std::pair<NodeIndex, uint32_t> unpack_handle(const EntryHandle h) noexcept {
            return {
                static_cast<NodeIndex>(h >> 32),
                static_cast<uint32_t>(h & 0xFFFFFFFFu)
            };
        }
        
        constexpr void update_entry_handle(const NodeIndex nodeIndex, uint16_t slot) noexcept {
            Entry& e = nodes[nodeIndex].entries[slot];
            if (nodes[nodeIndex].is_leaf) {
                if (e.back_ref)
                    *e.back_ref = pack_handle(nodeIndex, slot);
            } else
                nodes[e.child].parent = nodeIndex;
        }

        [[nodiscard]] constexpr Bounds compute_bounds(const Node& node) const noexcept {
            Bounds bounds = empty_box();
            for (uint16_t index = 0; index < node.count; ++index)
                bounds = bounds.merged_with(node.entries[index].box);
            return bounds;
        }
        
        // Choose subtree with minimum bounding-measure enlargement.
        [[nodiscard]] constexpr NodeIndex choose_leaf(NodeIndex nodeIndex, const Bounds& target) const noexcept {
            while (!nodes[nodeIndex].is_leaf) {
                const Node& node = nodes[nodeIndex];
                SCALAR bestEnlargement = std::numeric_limits<SCALAR>::max();
                SCALAR bestMeasure = std::numeric_limits<SCALAR>::max();
                NodeIndex bestChild = node.entries[0].child;
                for (uint16_t index = 0; index < node.count; ++index) {
                    const Bounds& entryBox = node.entries[index].box;
                    const SCALAR oldMeasure = measure(entryBox);
                    const SCALAR enlargement = entryBox.enlargement(target);
                    if (enlargement < bestEnlargement ||
                        (enlargement == bestEnlargement && oldMeasure < bestMeasure)) {
                        bestEnlargement = enlargement;
                        bestMeasure = oldMeasure;
                        bestChild = node.entries[index].child;
                    }
                }
                nodeIndex = bestChild;
            }
            
            return nodeIndex;
        }
        
        constexpr void recompute_ancestors(NodeIndex idx) noexcept {
            while (idx != kNullNode) {
                Node& node = nodes[idx];
                node.bounds = compute_bounds(node);
                const NodeIndex parent = node.parent;
                if (parent != kNullNode) {
                    Node& pnode = nodes[parent];
                    for (uint16_t index = 0; index < pnode.count; ++index) {
                        if (pnode.entries[index].child == idx) {
                            pnode.entries[index].box = node.bounds;
                            break;
                        }
                    }
                }
                idx = parent;
            }
        }
        
        // Guttman Quadratic Split
        constexpr void split_and_propagate(const NodeIndex node_idx) {
            const NodeIndex sibling_idx = allocate(nodes[node_idx].is_leaf);
            Node& node = nodes[node_idx];
            Node& sibling = nodes[sibling_idx];
            const uint16_t total = node.count; // MaxEntries + 1
            std::array<Entry, MAX_ENTRIES + 1> all{};
            for (uint16_t index = 0; index < total; ++index) {
                all[index] = std::move(node.entries[index]);
                node.entries[index].payload.reset();
                node.entries[index].back_ref = nullptr;
            }
            
            // 1. Pick Seeds: find pair wasting the most dead space when combined
            uint16_t seed1 = 0, seed2 = 1;
            SCALAR worst_waste = std::numeric_limits<SCALAR>::lowest();
            for (uint16_t index = 0; index < total; ++index) {
                for (uint16_t j = index + 1; j < total; ++j) {
                    const Bounds combined = all[index].box.merged_with(all[j].box);
                    const SCALAR waste = measure(combined) - measure(all[index].box) - measure(all[j].box);
                    if (waste > worst_waste) {
                        worst_waste = waste;
                        seed1 = index;
                        seed2 = j;
                    }
                }
            }
            std::array<bool, MAX_ENTRIES + 1> assigned{};
            assigned[seed1] = true;
            assigned[seed2] = true;
            node.count = 0;
            sibling.count = 0;
            auto add_to = [&](NodeIndex target_idx, uint16_t entry_i, Bounds& group_box) {
                Node& target = nodes[target_idx];
                const uint16_t slot = target.count++;
                group_box = (slot == 0) ? all[entry_i].box : group_box.merged_with(all[entry_i].box);
                target.entries[slot] = std::move(all[entry_i]);
                update_entry_handle(target_idx, slot);
            };
            Bounds box1{}, box2{};
            add_to(node_idx, seed1, box1);
            add_to(sibling_idx, seed2, box2);
            uint16_t remaining = total - 2;
            while (remaining > 0) {
                // Guarantee minimum fill factor
                if (node.count + remaining == MinEntries) {
                    for (uint16_t index = 0; index < total; ++index) {
                        if (!assigned[index]) {
                            add_to(node_idx, index, box1);
                            --remaining;
                        }
                    }
                    break;
                }
                if (sibling.count + remaining == MinEntries) {
                    for (uint16_t index = 0; index < total; ++index) {
                        if (!assigned[index]) {
                            add_to(sibling_idx, index, box2);
                            --remaining;
                        }
                    }
                    break;
                }
                // Pick Next: entry with greatest preference difference between groups
                uint16_t best_i = 0;
                SCALAR max_diff = SCALAR(-1);
                SCALAR best_d1 = SCALAR(0), best_d2 = SCALAR(0);
                for (uint16_t index = 0; index < total; ++index) {
                    if (assigned[index]) continue;
                    const SCALAR d1 = measure(box1.merged_with(all[index].box)) - measure(box1);
                    const SCALAR d2 = measure(box2.merged_with(all[index].box)) - measure(box2);
                    const SCALAR diff = Math::absolute_value(d1 - d2);
                    if (diff > max_diff) {
                        max_diff = diff;
                        best_i = index;
                        best_d1 = d1;
                        best_d2 = d2;
                    }
                }
                assigned[best_i] = true;
                --remaining;
                if (best_d1 < best_d2 || (best_d1 == best_d2 && measure(box1) < measure(box2)))
                    add_to(node_idx, best_i, box1);
                else
                    add_to(sibling_idx, best_i, box2);
            }
            node.bounds = box1;
            sibling.bounds = box2;
            // Propagate split upward
            if (node_idx == root) {
                const NodeIndex new_root = allocate(false);
                Node& r = nodes[new_root];
                r.count = 2;
                r.entries[0] = Entry{ .box = box1, .child = node_idx };
                r.entries[1] = Entry{ .box = box2, .child = sibling_idx };
                r.bounds = box1.merged_with(box2);
                nodes[node_idx].parent = new_root;
                nodes[sibling_idx].parent = new_root;
                root = new_root;
            } else {
                const NodeIndex parent_idx = node.parent;
                sibling.parent = parent_idx;
                Node& parent = nodes[parent_idx];
                for (uint16_t index = 0; index < parent.count; ++index) {
                    if (parent.entries[index].child == node_idx) {
                        parent.entries[index].box = box1;
                        break;
                    }
                }
                
                parent.entries[parent.count++] = Entry{ .box = box2, .child = sibling_idx };
                if (parent.count > MAX_ENTRIES)
                    split_and_propagate(parent_idx);
                else
                    recompute_ancestors(parent_idx);
            }
        }
        
        // Bottom-up reinsertion of underfull nodes (keeps tree balanced without pathological shapes)
        constexpr void condense_tree(const NodeIndex leaf_idx) {
            std::vector<Entry> orphaned_leaves;
            NodeIndex curr = leaf_idx;
            while (curr != root) {
                const NodeIndex parent_idx = nodes[curr].parent;
                Node& node = nodes[curr];
                Node& parent = nodes[parent_idx];
                if (node.count < MinEntries && node.is_leaf) {
                    // Remove entry from parent & reinsert orphaned leaf payloads
                    for (uint16_t index = 0; index < parent.count; ++index) {
                        if (parent.entries[index].child == curr) {
                            const uint16_t last = --parent.count;
                            if (index != last)
                                parent.entries[index] = std::move(parent.entries[last]);
                            parent.entries[last].child = kNullNode;
                            break;
                        }
                    }
                    for (uint16_t index = 0; index < node.count; ++index)
                        orphaned_leaves.push_back(std::move(node.entries[index]));
                    deallocate(curr);
                } else if (node.count == 0) {
                    for (uint16_t index = 0; index < parent.count; ++index) {
                        if (parent.entries[index].child == curr) {
                            const uint16_t last = --parent.count;
                            if (index != last)
                                parent.entries[index] = std::move(parent.entries[last]);
                            parent.entries[last].child = kNullNode;
                            break;
                        }
                    }
                    deallocate(curr);
                } else {
                    node.bounds = compute_bounds(node);
                    for (uint16_t index = 0; index < parent.count; ++index) {
                        if (parent.entries[index].child == curr) {
                            parent.entries[index].box = node.bounds;
                            break;
                        }
                    }
                }
                curr = parent_idx;
            }
            while (!nodes[root].is_leaf && nodes[root].count == 1) {
                const NodeIndex only_child = nodes[root].entries[0].child;
                deallocate(root);
                root = only_child;
                nodes[root].parent = kNullNode;
            }
            if (!nodes[root].is_leaf && nodes[root].count == 0) {
                nodes[root].is_leaf = true;
                nodes[root].bounds = empty_box();
            } else {
                nodes[root].bounds = compute_bounds(nodes[root]);
            }
            // Reinsert orphaned leaves
            for (auto& e : orphaned_leaves) {
                --size; // insert() increments size_
                const SCALAR saved_margin = fat_margin;
                fat_margin = SCALAR(0); // Box is already fattened
                try {
                    static_cast<void>(insert(e.box, std::move(*e.payload), e.back_ref));
                } catch (...) {
                    fat_margin = saved_margin;
                    throw;
                }
                fat_margin = saved_margin;
            }
        }

#pragma endregion

    public:

#pragma region Constructors

        // TODO: noexcept?
        constexpr explicit RTree(const size_t initialCapacity = 256, SCALAR fatMargin = SCALAR(0.05))
        : nodes(initialCapacity), free_stack(initialCapacity), fat_margin(fatMargin) {
            root = allocate(true);
        }

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr SCALAR get_fat_margin() const noexcept { return fat_margin; }
        [[nodiscard]] constexpr NodeIndex get_root() const noexcept { return root; }
        [[nodiscard]] constexpr size_t get_size() const noexcept { return size; }

#pragma endregion

#pragma region Insert, Remove, & Update

        /// @brief Inserts an item; if `external_handle` is provided, it stays automatically synchronized across node splits and removals.
        [[nodiscard]] EntryHandle insert(const Bounds& tight_box, PAYLOAD payload, EntryHandle* external_handle = nullptr) {
            const Bounds fat_box = (fat_margin > SCALAR(0)) ? fattened(tight_box, fat_margin) : tight_box;
            NodeIndex leaf = choose_leaf(root, fat_box);

            Entry entry{};
            entry.box = fat_box;
            entry.payload.emplace(std::move(payload));
            entry.back_ref = external_handle;

            const uint16_t slot = nodes[leaf].count;
            nodes[leaf].entries[slot] = std::move(entry);
            ++nodes[leaf].count;

            const EntryHandle handle = pack_handle(leaf, slot);
            if (external_handle)
                *external_handle = handle;

            if (nodes[leaf].count > MAX_ENTRIES)
                split_and_propagate(leaf);
            else
                recompute_ancestors(leaf);

            ++size;
            return handle;
        }

        constexpr void remove(const EntryHandle handle)
            noexcept (std::is_nothrow_move_constructible_v<Entry>)
        {
            if (handle == kNullHandle)
                return;

            const auto [node_idx, slot] = unpack_handle(handle);
            if (node_idx >= nodes.get_size())
                return;
            Node& node = nodes[node_idx];
            if (slot >= node.count || !node.is_leaf)
                return;

            if (node.entries[slot].back_ref)
                *node.entries[slot].back_ref = kNullHandle;

            // Swap-remove within the leaf node in O(1)
            const uint16_t last = node.count - 1;
            if (slot != last) {
                node.entries[slot] = std::move(node.entries[last]);
                update_entry_handle(node_idx, slot);
            }
            node.entries[last].payload.reset();
            node.entries[last].child = kNullNode;
            node.entries[last].back_ref = nullptr;
            --node.count;
            --size;

            condense_tree(node_idx);
        }

        /// @brief Hot method: Updates an object's AABB. Returns true if tree structure changed, false if the object stayed inside its fat AABB (zero tree mutation!).
        constexpr bool update(EntryHandle& handle, const Bounds& new_tight_box, const Vector& displacement = {})
        {
            if (handle == kNullHandle)
                return false;
            const auto [node_idx, slot] = unpack_handle(handle);
            if (node_idx >= nodes.get_size())
                return false;
            Node& node = nodes[node_idx];
            if (slot >= node.count || !node.is_leaf)
                return false;

            // Fast path: still inside existing fat AABB -> 0 tree updates!
            if (contains_box(node.entries[slot].box, new_tight_box))
                return false;

            PAYLOAD saved_payload = std::move(*node.entries[slot].payload);
            EntryHandle* back_ref = node.entries[slot].back_ref;
            remove(handle);

            // Predict motion by expanding fat AABB along velocity/displacement vector
            Bounds fat_box = fat_margin > SCALAR(0) ? fattened(new_tight_box, fat_margin) : new_tight_box;
            fat_box = expanded_along_motion(fat_box, displacement * SCALAR(2));

            // Insert with pre-fattened box (temporarily bypass double-fattening)
            const SCALAR saved_margin = fat_margin;
            fat_margin = SCALAR(0);
            try {
                handle = insert(fat_box, std::move(saved_payload), back_ref);
            } catch (...) {
                fat_margin = saved_margin;
                throw;
            }
            fat_margin = saved_margin;
            return true;
        }
        
#pragma endregion

#pragma region Queries

        // 1. Broadphase AABB Overlap Query
        template <typename Callback>
        constexpr void query_aabb(const Bounds& queryBox, Callback&& onHit) const {
            require(size != 0);
            
            Stack<CONTAINER_POLICY, NodeIndex> stack;
            if constexpr (stack.is_dynamic)
                stack.no_move_resize(nodes.get_size()); //. Guarantee: 1 allocation
            stack.push(root);
            while (!stack.is_empty()) {
                const NodeIndex node_index = stack.pop();
                const Node& node = nodes[node_index];
                if (!node.bounds.overlaps(queryBox))
                    continue;

                if (node.is_leaf) {
                    for (uint16_t index = 0; index < node.count; ++index) {
                        if (node.entries[index].box.overlaps(queryBox)) {
                            if constexpr (std::is_same_v<std::invoke_result_t<Callback&, const PAYLOAD&, const Bounds&>, bool>) {
                                if (!onHit(*node.entries[index].payload, node.entries[index].box))
                                    return;
                            } else
                                onHit(*node.entries[index].payload, node.entries[index].box);
                        }
                    }
                } else {
                    for (uint16_t index = 0; index < node.count; ++index)
                        if (node.entries[index].box.overlaps(queryBox))
                            stack.push(node.entries[index].child);
                }
            }
        }

        /// @brief All-Pairs Self-Collision Broadphase (Dual-Tree Traversal, Zero Duplicates)
        /// @details Runtime requirements: size >= 2
        template <typename CALLBACK>
        constexpr void query_all_pairs(CALLBACK&& on_pair) const {
            require(size >= 2);

            traverse_self_pairs(root, root, on_pair);
        }

        /// @brief Frustum / Half-Space Culling (e.g. Broadphase Camera or Convex Hull Planes)
        /// Plane format: {nx, ny, nz, d} where nxx + nyy + nz*z + d >= 0 is inside
        /// @details Runtime requirements: size != 0
        template <size_t NumPlanes, typename CALLBACK>
        constexpr void query_planes(const std::array<std::array<SCALAR, Dim + 1>, NumPlanes>& planes, CALLBACK&& onVisible) const {
            require(size != 0);

            Stack<CONTAINER_POLICY, NodeIndex> stack;
            if constexpr (stack.is_dynamic)
                stack.no_move_resize(nodes.get_size()); //. Guarantee: 1 allocation
            stack.push(root);
            while (!stack.is_empty()) {
                const Node& node = nodes[stack.pop()];
                if (!overlaps_planes(node.bounds, planes))
                    continue;
                
                if (node.is_leaf) {
                    for (uint16_t index = 0; index < node.count; ++index)
                        if (overlaps_planes(node.entries[index].box, planes))
                            onVisible(*node.entries[index].payload, node.entries[index].box);
                } else {
                    for (uint16_t index = 0; index < node.count; ++index)
                        stack.push(node.entries[index].child);
                }
            }
        }

        /// @brief Parametric Slab Raycast (Finds closest hit or all hits along ray)
        /// Callback signature: Scalar(const Payload&, Scalar current_max_t) -> new_max_t
        /// Return new_max_t = 0 for immediate early-out, or hit_t to clip ray length!
        /// @details Runtime requirements: size != 0
        template <typename HitCallback>
        constexpr void raycast(
            const Vector& origin,
            const Vector& direction,
            SCALAR max_t,
            HitCallback&& onHit
        ) const {
            require(size != 0);

            Stack<CONTAINER_POLICY, NodeIndex> stack;
            if constexpr (stack.is_dynamic)
                stack.no_move_resize(nodes.get_size()); //. Guarantee: 1 allocation
            stack.push(root);
            while (!stack.is_empty()) {
                const Node& node = nodes[stack.pop()];
                if (!intersect_ray_aabb(origin, direction, max_t, node.bounds))
                    continue;
                if (node.is_leaf) {
                    for (uint16_t index = 0; index < node.count; ++index) {
                        if (intersect_ray_aabb(origin, direction, max_t, node.entries[index].box)) {
                            max_t = onHit(*node.entries[index].payload, max_t);
                            if (max_t <= SCALAR(0))
                                return;
                        }
                    }
                } else {
                    // Visit intersecting children as they are found.
                    for (uint16_t index = 0; index < node.count; ++index)
                        if (intersect_ray_aabb(origin, direction, max_t, node.entries[index].box))
                            stack.push(node.entries[index].child);
                }
            }
        }
        
        /// @brief Swept AABB / Shapecast (Minkowski sum expansion of tree boxes by half_extents)
        /// @details Runtime requirements: size != 0
        template <typename CALLBACK>
        constexpr void sweep_aabb(const Bounds& movingBox, const Vector& displacement, CALLBACK&& onHit) const {
            require(size != 0);

            const Vector origin = movingBox.center();
            const Vector half_extents = movingBox.dimensions() * SCALAR(0.5);
            SCALAR max_t = SCALAR(1);
            
            Stack<CONTAINER_POLICY, NodeIndex> stack;
            if constexpr (stack.is_dynamic)
                stack.no_move_resize(nodes.get_size()); //. Guarantee: 1 allocation
            stack.push(root);
            while (!stack.is_empty()) {
                const Node& node = nodes[stack.pop()];
                if (const Bounds expanded = expanded_by_extents(node.bounds, half_extents);
                    !intersect_ray_aabb(origin, displacement, max_t, expanded))
                    continue;
                if (node.is_leaf) {
                    for (uint16_t index = 0; index < node.count; ++index) {
                        if (const Bounds leaf_expanded = expanded_by_extents(node.entries[index].box, half_extents);
                            intersect_ray_aabb(origin, displacement, max_t, leaf_expanded)) {
                            max_t = onHit(*node.entries[index].payload, max_t);
                            if (max_t <= SCALAR(0))
                                return;
                        }
                    }
                } else {
                    for (uint16_t index = 0; index < node.count; ++index)
                        stack.push(node.entries[index].child);
                }
            }
        }

        /// @brief Nearest-Neighbor Query (Branch-and-Bound Pruning)
        template <typename ExactDistFn>
        constexpr bool nearest(
            const Vector& point,
            const SCALAR maxRadius,
            ExactDistFn&& exactDistanceSquared,
            PAYLOAD& outPayload,
            SCALAR& outDistanceSquared
        ) const
            noexcept (concepts::NothrowResizableStorage<Stack<ContainerPolicy<HeapStoragePolicy<NodeIndex>>, NodeIndex>>)
        {
            if (size == 0) {
                outDistanceSquared = maxRadius * maxRadius;
                return false;
            }

            SCALAR best_sq = maxRadius * maxRadius;
            bool found = false;
            Stack<CONTAINER_POLICY, NodeIndex> stack;
            if constexpr (stack.is_dynamic)
                stack.no_move_resize(nodes.get_size()); //. Guarantee: 1 allocation
            stack.push(root);
            while (!stack.is_empty()) {
                const Node& node = nodes[stack.pop()];
                if (node.bounds.distance_squared_from(point) > best_sq)
                    continue;
                if (node.is_leaf) {
                    for (uint16_t index = 0; index < node.count; ++index) {
                        if (node.entries[index].box.distance_squared_from(point) <= best_sq) {
                            const SCALAR d_sq = exactDistanceSquared(*node.entries[index].payload, point);
                            if (!found || d_sq < best_sq) {
                                best_sq = d_sq;
                                outPayload = *node.entries[index].payload;
                                found = true;
                            }
                        }
                    }
                } else {
                    // Visit closer child first to tighten best_sq bound earlier
                    std::array<std::pair<SCALAR, NodeIndex>, MAX_ENTRIES> children{};
                    for (uint16_t index = 0; index < node.count; ++index)
                        children[index] = { node.entries[index].box.distance_squared_from(point), node.entries[index].child };
                    std::sort(children.begin(), children.begin() + node.count,
                    [](const auto& a, const auto& b) { return a.first > b.first; });
                    for (uint16_t index = 0; index < node.count; ++index)
                        if (children[index].first <= best_sq)
                            stack.push(children[index].second);
                }
            }

            outDistanceSquared = best_sq;
            return found;
        }

#pragma endregion

#pragma region Testing

        [[nodiscard]] static bool run_tests()
            requires requires { PAYLOAD{ 1 }; { PAYLOAD{ 1 } == PAYLOAD{ 1 } } -> std::convertible_to<bool>; }
        {
            RTree tree(16, SCALAR(0.05));
            const auto make_box = [](const SCALAR minimum_x, const SCALAR minimum_y,
                const SCALAR maximum_x, const SCALAR maximum_y) {
                return Bounds{
                    .minimums = Vector{ .x = minimum_x, .y = minimum_y },
                    .maximums = Vector{ .x = maximum_x, .y = maximum_y }
                };
            };

            EntryHandle firstHandle = kNullHandle;
            EntryHandle secondHandle = kNullHandle;
            const Bounds firstBox = make_box(0, 0, 1, 1);
            const Bounds secondBox = make_box(2, 0, 3, 1);
            const EntryHandle insertedFirst = tree.insert(firstBox, PAYLOAD{ 1 }, &firstHandle);
            const EntryHandle insertedSecond = tree.insert(secondBox, PAYLOAD{ 2 }, &secondHandle);
            if (tree.get_size() != 2 || insertedFirst != firstHandle || insertedSecond != secondHandle
                || firstHandle == kNullHandle || secondHandle == kNullHandle)
                return false;

            size_t overlapCount = 0;
            tree.query_aabb(firstBox, [&overlapCount](const PAYLOAD&, const Bounds&) { ++overlapCount; });
            if (overlapCount != 1)
                return false;

            if (tree.update(firstHandle, make_box(0.01, 0.01, 1.01, 1.01)))
                return false;
            if (!tree.update(firstHandle, make_box(5, 5, 6, 6)) || tree.get_size() != 2)
                return false;

            size_t rayHits = 0;
            tree.raycast(Vector{ .x = -1, .y = 0.5 }, Vector{ .x = 1, .y = 0 }, SCALAR(10),
                [&rayHits](const PAYLOAD&, const SCALAR max_t) { ++rayHits; return max_t; });
            if (rayHits == 0)
                return false;

            PAYLOAD nearestPayload{ 0 };
            SCALAR nearestDistance = 0;
            if (!tree.nearest(Vector{ .x = 2.5, .y = 0.5 }, SCALAR(10),
                [](const PAYLOAD&, const Vector&) { return SCALAR(1); }, nearestPayload, nearestDistance)
                || nearestDistance != SCALAR(1))
                return false;

            tree.remove(secondHandle);
            tree.remove(firstHandle);
            return tree.get_size() == 0 && firstHandle == kNullHandle && secondHandle == kNullHandle;
        }

#pragma endregion

#pragma endregion

    };

}
