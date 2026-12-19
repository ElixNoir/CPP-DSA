#pragma once

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "../General/Container.hpp"
#include "../Lists/Stack.hpp"

template<DSA::concepts::ContainerPolicy CONTAINER_POLICY = DSA::ContainerPolicy<DSA::HeapStoragePolicy<> > >
class SerialTimingWheel {
public:
#pragma region Definitions

    using Tick = uint64_t;
    using INDEX = typename CONTAINER_POLICY::INDEX;
    static constexpr Tick kNoEvent = std::numeric_limits<Tick>::max();
    static constexpr INDEX kNoIndex = CONTAINER_POLICY::invalid_index;

    static constexpr size_t kL0Bits = 8;
    static constexpr size_t kL1Bits = 8;
    static constexpr size_t kL0Size = size_t{1} << kL0Bits;
    static constexpr size_t kL1Size = size_t{1} << kL1Bits;
    static constexpr Tick kL0Mask = kL0Size - 1;
    static constexpr Tick kL1Mask = kL1Size - 1;
    static constexpr Tick kWheelSpan = Tick{1} << (kL0Bits + kL1Bits);

    struct TaskNode {
        TaskNode *prev = nullptr;
        TaskNode *next = nullptr;
        Tick deadline = 0;
        INDEX tracking_index = kNoIndex;

        void (*invoke)(TaskNode *) noexcept = nullptr;

        void (*destroy)(TaskNode *) noexcept = nullptr;

        [[nodiscard]] constexpr bool is_scheduled() const noexcept { return prev != nullptr; }
    };

    struct Bucket {
        TaskNode sentinel;

        constexpr Bucket() noexcept {
            sentinel.prev = &sentinel;
            sentinel.next = &sentinel;
        }

        [[nodiscard]] constexpr bool empty() const noexcept {
            return sentinel.next == &sentinel;
        }

        constexpr void push(TaskNode *node) noexcept {
            node->prev = sentinel.prev;
            node->next = &sentinel;
            sentinel.prev->next = node;
            sentinel.prev = node;
        }

        constexpr TaskNode *take_all() noexcept {
            if (empty())
                return nullptr;
            TaskNode *const first = sentinel.next;
            sentinel.prev->next = nullptr;
            sentinel.prev = &sentinel;
            sentinel.next = &sentinel;
            return first;
        }
    };

    struct Bitmask256 {
        std::array<uint64_t, 4> words{};

        constexpr void set(const size_t index) noexcept { words[index >> 6] |= uint64_t{1} << (index & 63); }
        constexpr void clear(const size_t index) noexcept { words[index >> 6] &= ~(uint64_t{1} << (index & 63)); }
        constexpr void reset() noexcept { words = {}; }

        [[nodiscard]] constexpr size_t distance_from(const size_t start_index) const noexcept {
            for (size_t distance = 0; distance < 256; ++distance) {
                const size_t index = (start_index + distance) & 255;
                if ((words[index >> 6] & (uint64_t{1} << (index & 63))) != 0)
                    return distance;
            }
            return 256;
        }
    };

#pragma endregion

protected:
#pragma region Properties

    Tick current_tick_ = 0;
    size_t pending_count_ = 0;
    Bitmask256 l0_mask_{};
    Bitmask256 l1_mask_{};
    std::array<Bucket, kL0Size> l0_{};
    std::array<Bucket, kL1Size> l1_{};
    Bucket overflow_{};
    DSA::Stack<CONTAINER_POLICY, TaskNode *> tracked_nodes_;
    DSA::Stack<CONTAINER_POLICY, INDEX> free_tracking_slots_;

#pragma endregion

#pragma region Methods

    [[nodiscard]] constexpr static INDEX initial_capacity(const size_t requested) {
        return static_cast<INDEX>(std::min(std::max<size_t>(requested, 1), CONTAINER_POLICY::maximum_capacity));
    }

    constexpr void ensure_tracking_capacity() {
        if (tracked_nodes_.can_push())
            return;
        if constexpr (CONTAINER_POLICY::is_dynamic) {
            const size_t current = tracked_nodes_.get_capacity();
            const size_t maximum = CONTAINER_POLICY::maximum_capacity;
            if (current >= maximum)
                throw std::length_error("SerialTimingWheel pending event capacity exceeded");
            tracked_nodes_.expand();
            free_tracking_slots_.expand();
        } else
            throw std::length_error("SerialTimingWheel inline event capacity exceeded");
    }

    constexpr void track_node(TaskNode *const node) {
        if (free_tracking_slots_.can_pop()) {
            node->tracking_index = free_tracking_slots_.pop();
            tracked_nodes_[node->tracking_index] = node;
        } else {
            ensure_tracking_capacity();
            node->tracking_index = tracked_nodes_.get_size();
            tracked_nodes_.push(node);
        }
    }

    constexpr void untrack_node(TaskNode *const node) noexcept {
        if (node->tracking_index == kNoIndex)
            return;
        tracked_nodes_[node->tracking_index] = nullptr;
        free_tracking_slots_.push(node->tracking_index);
        node->tracking_index = kNoIndex;
    }

    constexpr void cascade_bucket(Bucket &bucket) noexcept {
        TaskNode *list = bucket.take_all();
        while (list) {
            TaskNode *const current = list;
            list = list->next;
            current->prev = nullptr;
            current->next = nullptr;
            insert_node(current);
        }
    }

    constexpr void insert_node(TaskNode *node) noexcept {
        if (const Tick delta = node->deadline - current_tick_; delta < kL0Size) {
            const size_t index = node->deadline & kL0Mask;
            l0_[index].push(node);
            l0_mask_.set(index);
        } else if (delta < kWheelSpan) {
            const size_t index = (node->deadline >> kL0Bits) & kL1Mask;
            l1_[index].push(node);
            l1_mask_.set(index);
        } else
            overflow_.push(node);
    }

    constexpr void unlink_node(TaskNode *node) noexcept {
        const Tick delta = node->deadline - current_tick_;
        node->prev->next = node->next;
        node->next->prev = node->prev;
        node->prev = nullptr;
        node->next = nullptr;
        --pending_count_;

        if (delta < kL0Size) {
            const size_t index = node->deadline & kL0Mask;
            if (l0_[index].empty())
                l0_mask_.clear(index);
        } else if (delta < kWheelSpan) {
            const size_t index = (node->deadline >> kL0Bits) & kL1Mask;
            if (l1_[index].empty())
                l1_mask_.clear(index);
        }
    }

    constexpr static void update_earliest(const Bucket &bucket, const Tick current, Tick &earliest,
                                          bool &found) noexcept {
        for (const TaskNode *node = bucket.sentinel.next; node != &bucket.sentinel; node = node->next) {
            if (const Tick delay = node->deadline - current; !found || delay < earliest) {
                earliest = delay;
                found = true;
            }
        }
    }

#pragma endregion

public:
#pragma region Constructors

    constexpr explicit SerialTimingWheel(const size_t initialCapacity)
        : tracked_nodes_(initial_capacity(initialCapacity)),
          free_tracking_slots_(initial_capacity(initialCapacity)) {
    }

    SerialTimingWheel(const SerialTimingWheel &) = delete;

#pragma endregion

#pragma region Destructors

    constexpr ~SerialTimingWheel() { clear(); }

#pragma endregion

#pragma region Assignment

    SerialTimingWheel &operator=(const SerialTimingWheel &) = delete;

#pragma endregion

#pragma region Methods

    constexpr void schedule_node(TaskNode *node, const Tick delay_steps) {
        if (!node)
            return;
        if (node->is_scheduled()) {
            unlink_node(node);
            untrack_node(node);
        }

        track_node(node);
        node->deadline = current_tick_ + (delay_steps == 0 ? 1 : delay_steps);
        insert_node(node);
        ++pending_count_;
    }

    template<std::invocable F>
    constexpr TaskNode *schedule(const Tick delay_steps, F &&function) {
        using Function = std::decay_t<F>;
        struct CallableNode : TaskNode {
            Function function;

            explicit CallableNode(F &&fn) : function(std::forward<F>(fn)) {
                this->invoke = [](TaskNode *base) noexcept {
                    auto *self = static_cast<CallableNode *>(base);
                    self->function();
                    delete self;
                };
                this->destroy = [](TaskNode *base) noexcept {
                    delete static_cast<CallableNode *>(base);
                };
            }
        };

        auto *node = new CallableNode(std::forward<F>(function));
        try {
            schedule_node(node, delay_steps);
        } catch (...) {
            delete node;
            throw;
        }
        return node;
    }

    constexpr void cancel(TaskNode *node) noexcept {
        if (!node || !node->is_scheduled())
            return;

        unlink_node(node);
        untrack_node(node);
        if (node->destroy)
            node->destroy(node);
    }

    // Returns the exact number of ticks until the next event, or kNoEvent.
    [[nodiscard]] constexpr Tick next_event_delay() const noexcept {
        if (pending_count_ == 0)
            return kNoEvent;

        Tick earliest = 0;
        bool found = false;
        for (const Bucket &bucket: l0_)
            update_earliest(bucket, current_tick_, earliest, found);
        for (const Bucket &bucket: l1_)
            update_earliest(bucket, current_tick_, earliest, found);
        update_earliest(overflow_, current_tick_, earliest, found);
        return found ? earliest : kNoEvent;
    }

    constexpr size_t step() noexcept {
        ++current_tick_;
        const size_t l0_index = current_tick_ & kL0Mask;
        if (l0_index == 0) {
            const size_t l1_index = (current_tick_ >> kL0Bits) & kL1Mask;
            l1_mask_.clear(l1_index);
            cascade_bucket(l1_[l1_index]);
            if (l1_index == 0)
                cascade_bucket(overflow_);
        }

        l0_mask_.clear(l0_index);
        TaskNode *list = l0_[l0_index].take_all();
        size_t executed = 0;
        while (list) {
            TaskNode *const current = list;
            list = list->next;
            current->prev = nullptr;
            current->next = nullptr;
            --pending_count_;
            ++executed;
            untrack_node(current);
            if (current->invoke)
                current->invoke(current);
        }
        return executed;
    }

    constexpr size_t advance(const Tick max_steps) noexcept {
        Tick remaining = max_steps;
        size_t total_executed = 0;
        while (remaining > 0) {
            const Tick delay = next_event_delay();
            const Tick steps_to_l0_wrap = kL0Size - (current_tick_ & kL0Mask);
            Tick jump = std::min(remaining, steps_to_l0_wrap - 1);
            if (delay != kNoEvent && delay > 0)
                jump = std::min(jump, delay - 1);
            current_tick_ += jump;
            remaining -= jump;
            if (remaining == 0)
                break;
            total_executed += step();
            --remaining;
        }
        return total_executed;
    }

    [[nodiscard]] constexpr Tick now() const noexcept { return current_tick_; }
    [[nodiscard]] constexpr size_t pending() const noexcept { return pending_count_; }

    constexpr void clear() noexcept {
        const auto drain = [this](Bucket &bucket) noexcept {
            TaskNode *list = bucket.take_all();
            while (list) {
                TaskNode *const current = list;
                list = list->next;
                current->prev = nullptr;
                current->next = nullptr;
                untrack_node(current);
                if (current->destroy)
                    current->destroy(current);
            }
        };

        for (Bucket &bucket: l0_)
            drain(bucket);
        for (Bucket &bucket: l1_)
            drain(bucket);
        drain(overflow_);
        l0_mask_.reset();
        l1_mask_.reset();
        pending_count_ = 0;
    }

#pragma region Memory Management

    constexpr void expand(const float ratio = 1.5)
        noexcept (noexcept(grow(Algorithms::Math::ceiling(Base::get_capacity() * ratio))))
        requires (is_dynamic && !is_offset && !is_sparse) {
        require(Base::get_capacity() > 0);
        grow(Algorithms::Math::ceiling(Base::get_capacity() * ratio));
    }

    constexpr void grow(const INDEX newCapacity)
        noexcept (noexcept(helper_resize<ResizeOperation::GROW>(newCapacity)))
        requires (is_dynamic && !is_offset && !is_sparse) {
        helper_resize<ResizeOperation::GROW>(newCapacity);
    }

#pragma endregion

#pragma endregion
};
