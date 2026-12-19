#pragma once

#include <algorithm>
#include <atomic>
#include <concepts>
#include <condition_variable>
#include <iterator>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>

#include "General/Container.hpp"
#include "Lists/Deque.hpp"
#include "Lists/Stack.hpp"

#ifdef __cpp_lib_hardware_interference_size
using std::hardware_destructive_interference_size;
#else
inline constexpr size_t hardware_destructive_interference_size = 64;
#endif

namespace DSA {
    // Thread-safe deque with owner-side LIFO pop and thief-side FIFO steal semantics.
    template <typename T, concepts::ContainerPolicy CONTAINER_POLICY = ContainerPolicy<HeapStoragePolicy<>>>
    class ChaseLevDeque {
    protected:

        using INDEX = typename CONTAINER_POLICY::INDEX;

        [[nodiscard]] static INDEX initial_capacity(const size_t requested) {
            const size_t capacity = std::min(requested, static_cast<size_t>(CONTAINER_POLICY::maximum_capacity));
            if (capacity == 0)
                throw std::length_error("ChaseLevDeque requires nonzero capacity");
            return static_cast<INDEX>(capacity);
        }

#pragma region Properties

        std::mutex mutex_;
        Deque<CONTAINER_POLICY, T> items_;

        constexpr void ensure_capacity() {
            if (items_.can_enqueue())
                return;
            if constexpr (CONTAINER_POLICY::is_dynamic) {
                const size_t current = items_.get_capacity();
                const size_t maximum = CONTAINER_POLICY::maximum_capacity;
                if (current >= maximum)
                    throw std::length_error("ChaseLevDeque capacity exceeded");
                const size_t next = current == 0 ? 1 : current > maximum / 2 ? maximum : current * 2;
                items_.grow(static_cast<INDEX>(next));
            } else
                throw std::length_error("ChaseLevDeque inline capacity exceeded");
        }

#pragma endregion

    public:

#pragma region Constructors
        
        constexpr explicit ChaseLevDeque(const size_t initialCapacity)
            : items_(initial_capacity(initialCapacity)) {}

        ChaseLevDeque(const ChaseLevDeque&) = delete;

#pragma endregion

#pragma region Assignment

        ChaseLevDeque& operator=(const ChaseLevDeque&) = delete;
        
#pragma endregion

#pragma region Methods

        void push(T item) {
            std::lock_guard lock(mutex_);
            ensure_capacity();
            items_.add_back(std::move(item));
        }

        bool pop(T& output) {
            std::lock_guard lock(mutex_);
            if (items_.is_empty())
                return false;
            output = std::move(items_.peek_back());
            items_.remove_back();
            return true;
        }

        bool steal(T& output) {
            std::lock_guard lock(mutex_);
            if (items_.is_empty())
                return false;
            output = std::move(items_.peek_front());
            items_.remove_front();
            return true;
        }

#pragma endregion

    };

    struct MpscNode {
        std::atomic<MpscNode*> next{nullptr};
        void (*invoke)(MpscNode*) noexcept = nullptr;
    };

    template <concepts::ContainerPolicy CONTAINER_POLICY = ContainerPolicy<HeapStoragePolicy<>>>
    class MpscIngressQueue {
    protected:

        using INDEX = typename CONTAINER_POLICY::INDEX;

        [[nodiscard]] static INDEX initial_capacity(const size_t requested) {
            const size_t capacity = std::min(requested, static_cast<size_t>(CONTAINER_POLICY::maximum_capacity));
            if (capacity == 0)
                throw std::length_error("MpscIngressQueue requires nonzero capacity");
            return static_cast<INDEX>(capacity);
        }

#pragma region Properties

        std::mutex mutex_;
        Deque<CONTAINER_POLICY, MpscNode*> nodes_;

        void ensure_capacity() {
            if (nodes_.can_enqueue())
                return;
            if constexpr (CONTAINER_POLICY::is_dynamic) {
                const size_t current = nodes_.get_capacity();
                const size_t maximum = CONTAINER_POLICY::maximum_capacity;
                if (current >= maximum)
                    throw std::length_error("MpscIngressQueue capacity exceeded");
                const size_t next = current == 0 ? 1 : current > maximum / 2 ? maximum : current * 2;
                nodes_.grow(static_cast<INDEX>(next));
            } else
                throw std::length_error("MpscIngressQueue inline capacity exceeded");
        }

#pragma endregion

    public:

#pragma region Methods

        explicit MpscIngressQueue(const size_t initialCapacity = 1024)
            : nodes_(initial_capacity(initialCapacity)) {}

        void push(MpscNode* node) {
            if (!node)
                return;
            std::lock_guard lock(mutex_);
            ensure_capacity();
            nodes_.add_back(node);
        }

        MpscNode* try_pop() {
            std::lock_guard lock(mutex_);
            if (nodes_.is_empty())
                return nullptr;
            MpscNode* const node = nodes_.peek_front();
            nodes_.remove_front();
            return node;
        }

#pragma endregion

    };

    template <concepts::ContainerPolicy CONTAINER_POLICY = ContainerPolicy<HeapStoragePolicy<>>>
    class WorkDistributor {
    public:

#pragma region Definitions

        struct Task {
            void (*invoke)(void*) noexcept = nullptr;
            void* data = nullptr;

            constexpr void operator()() const noexcept {
                if (invoke)
                    invoke(data);
            }
        };

#pragma endregion

    protected:

#pragma region Properties

        using INDEX = typename CONTAINER_POLICY::INDEX;

        size_t total_slots_;
        std::mutex queue_mutex_;
        std::condition_variable queue_condition_;
        Deque<CONTAINER_POLICY, Task> tasks_;
        bool stopping_ = false;
        Stack<CONTAINER_POLICY, std::jthread> workers_;

#pragma endregion

#pragma region Methods

        [[nodiscard]] static INDEX initial_queue_capacity() {
            const size_t requested = 1024;
            const size_t capacity = std::min(requested, static_cast<size_t>(CONTAINER_POLICY::maximum_capacity));
            if (capacity == 0)
                throw std::length_error("WorkDistributor requires nonzero queue capacity");
            return static_cast<INDEX>(capacity);
        }

        [[nodiscard]] static INDEX worker_capacity(const size_t count) {
            if (count > CONTAINER_POLICY::maximum_capacity)
                throw std::length_error("WorkDistributor worker capacity exceeded");
            return static_cast<INDEX>(count);
        }

        void ensure_queue_capacity() {
            if (tasks_.can_enqueue())
                return;
            if constexpr (CONTAINER_POLICY::is_dynamic) {
                const size_t current = tasks_.get_capacity();
                const size_t maximum = CONTAINER_POLICY::maximum_capacity;
                if (current >= maximum)
                    throw std::length_error("WorkDistributor task capacity exceeded");
                const size_t next = current == 0 ? 1 : current > maximum / 2 ? maximum : current * 2;
                tasks_.grow(static_cast<INDEX>(next));
            } else
                throw std::length_error("WorkDistributor inline task capacity exceeded");
        }

        void enqueue(Task task) {
            {
                std::lock_guard lock(queue_mutex_);
                if (stopping_)
                    throw std::runtime_error("WorkDistributor is stopping");
                ensure_queue_capacity();
                tasks_.add_back(task);
            }
            queue_condition_.notify_one();
        }

        bool try_run_task() {
            Task task;
            {
                std::lock_guard lock(queue_mutex_);
                if (tasks_.is_empty())
                    return false;
                task = tasks_.peek_front();
                tasks_.remove_front();
            }
            task();
            return true;
        }

        template <typename SHARED_STATE>
        void wait_for_chunks(const std::shared_ptr<SHARED_STATE>& state) {
            while (state->remaining.load(std::memory_order_acquire) != 0) {
                if (!try_run_task())
                    std::this_thread::yield();
            }
        }

        void worker_loop() {
            while (true) {
                Task task;
                {
                    std::unique_lock lock(queue_mutex_);
                    queue_condition_.wait(lock, [this] { return stopping_ || !tasks_.is_empty(); });
                    if (tasks_.is_empty()) {
                        if (stopping_)
                            return;
                        continue;
                    }
                    task = tasks_.peek_front();
                    tasks_.remove_front();
                }
                task();
            }
        }

#pragma endregion

    public:

#pragma region Constructors

        explicit WorkDistributor(const size_t num_threads = std::thread::hardware_concurrency())
            : total_slots_(num_threads == 0 ? 1 : num_threads),
              tasks_(initial_queue_capacity()),
              workers_(worker_capacity(total_slots_ == 1 ? 1 : total_slots_ - 1)) {
            const size_t worker_count = total_slots_ == 1 ? 1 : total_slots_ - 1;
            try {
                for (size_t index = 0; index < worker_count; ++index)
                    workers_.emplace([this] { worker_loop(); });
            } catch (...) {
                {
                    std::lock_guard lock(queue_mutex_);
                    stopping_ = true;
                }
                queue_condition_.notify_all();
                throw;
            }
        }

        WorkDistributor(const WorkDistributor&) = delete;

#pragma endregion

#pragma region Destructors

        ~WorkDistributor() {
            {
                std::lock_guard lock(queue_mutex_);
                stopping_ = true;
            }
            queue_condition_.notify_all();
        }

#pragma endregion

#pragma region Assignment

        WorkDistributor& operator=(const WorkDistributor&) = delete;

#pragma endregion

#pragma region Methods

        // May be called concurrently from workers and external threads.
        template <std::invocable F>
        void submit(F&& function) {
            using Function = std::decay_t<F>;
            auto* const callable = new Function(std::forward<F>(function));
            try {
                enqueue(Task{
                    .invoke = [](void* data) noexcept {
                        std::unique_ptr<Function> owned(static_cast<Function*>(data));
                        (*owned)();
                    },
                    .data = callable
                });
            } catch (...) {
                delete callable;
                throw;
            }
        }

        // Runs the range synchronously while pool workers and the caller share the chunks.
        template <std::contiguous_iterator ITERATOR, typename FUNCTION>
        void parallel_for(ITERATOR first, ITERATOR last, FUNCTION&& function, size_t min_grain = 1024) {
            const auto total = static_cast<size_t>(std::distance(first, last));
            require(total > 0);

            auto* const data = std::to_address(first);
            if (min_grain == 0)
                min_grain = 1;
            if (total <= min_grain || total_slots_ == 1) {
                for (size_t index = 0; index < total; ++index)
                    function(data[index]);
                return;
            }

            using Function = std::decay_t<FUNCTION>;
            struct SharedState {
                std::atomic<size_t> next_chunk{0};
                std::atomic<size_t> remaining;
                size_t total;
                size_t chunk_size;
                size_t chunk_count;
                decltype(data) values;
                Function function;

                SharedState(const size_t count, const size_t chunk, const size_t chunks,
                            decltype(data) input, FUNCTION&& fn)
                    : remaining(chunks), total(count), chunk_size(chunk), chunk_count(chunks),
                      values(input), function(std::forward<FUNCTION>(fn)) {}
            };

            const size_t max_chunks = total_slots_ > std::numeric_limits<size_t>::max() / 4
                ? total : total_slots_ * 4;
            const size_t required_chunks = 1 + (total - 1) / min_grain;
            const size_t chunk_count = std::min(max_chunks, required_chunks);
            const size_t chunk_size = 1 + (total - 1) / chunk_count;
            auto state = std::make_shared<SharedState>(total, chunk_size, chunk_count, data,
                                                       std::forward<FUNCTION>(function));

            auto run_chunk = [state]() noexcept {
                const size_t chunk = state->next_chunk.fetch_add(1, std::memory_order_relaxed);
                if (chunk >= state->chunk_count)
                    return;
                const size_t begin = chunk * state->chunk_size;
                const size_t end = std::min(begin + state->chunk_size, state->total);
                for (size_t index = begin; index < end; ++index)
                    state->function(state->values[index]);
                state->remaining.fetch_sub(1, std::memory_order_release);
            };

            try {
                for (size_t chunk = 1; chunk < chunk_count; ++chunk)
                    submit(run_chunk);
            } catch (...) {
                while (state->next_chunk.load(std::memory_order_relaxed) < chunk_count)
                    run_chunk();
                wait_for_chunks(state);
                throw;
            }

            run_chunk();
            wait_for_chunks(state);
        }

#pragma endregion
    };
}