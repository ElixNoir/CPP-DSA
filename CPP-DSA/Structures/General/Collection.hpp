#pragma once

#include <span>

#include "Aggregation.hpp"
#include "Container.hpp"

namespace DSA {
    namespace concepts {
        template<typename T>
        concept CollectionDerivation = ContainerDerivation<T>
                                       && requires(T t)
                                       {
                                           { T::is_sparse } -> std::same_as<const bool &>;
                                       };

        template<typename T>
        concept Collection = Container<T>
                             && CollectionDerivation<T>
                             && requires(
                                 T t, typename T::INDEX index, typename T::T value)
                             {
                                 { t.can_add(index) } -> std::same_as<bool>;
                                 //{ t.can_emplace(index) } -> std::same_as<bool>;
                                 { t.can_remove(index) } -> std::same_as<bool>;
                                 { t.is_empty() } -> std::same_as<bool>;
                                 { t.is_full() } -> std::same_as<bool>;
                                 { t.get_size() } -> std::same_as<typename T::INDEX>;
                                 { t.add(value) };
                                 //{ t.emplace(value) };
                                 { t.remove(index) };
                             };

        template<typename T>
        concept CompleteCollection = Collection<T>
                                     && requires(T t, typename T::INDEX index, typename T::T *source)
                                     {
                                         { t.add_many(source) };
                                         { t.remove_many(index) };
                                     };
    }

    struct CollectionDerivation : ContainerDerivation {
        constexpr static bool is_sparse = false;
    };

    /**
     * @brief A capacity-bounded collection that tracks the number of constructed elements.
     *
     * @tparam ContainerPolicy Storage policy used for the elements.
     * @tparam T_ Element type; its destructor must not throw.
     * @tparam D Derivation policy describing sparse and offset storage.
     */
    template<concepts::ContainerPolicy ContainerPolicy, typename T_, typename D = CollectionDerivation>
        requires std::is_nothrow_destructible_v<T_>
    class Collection : public ContainerPolicy::template STRUCTURE<T_> {
    public:
#pragma region Definitions

        using Base = ContainerPolicy::template STRUCTURE<T_>;
        using typename Base::ALLOCATOR;
        using typename Base::INDEX;
        using typename Base::T;

        constexpr static bool is_dynamic = Base::is_dynamic;

        constexpr static bool is_offset = D::is_offset;
        constexpr static bool is_sparse = D::is_sparse;

#pragma endregion

    protected:
#pragma region Properties

        INDEX size = 0;

#pragma endregion

#pragma region Methods

        template<ResizeOperation RESIZE_OPERATION>
        [[nodiscard]] constexpr INDEX get_target_size(const INDEX newCapacity) noexcept {
            if constexpr (RESIZE_OPERATION == ResizeOperation::GROW)
                return get_size();
            else
                return Aggregation::minimum(newCapacity, get_size());
        }

        template<ResizeOperation RESIZE_OPERATION>
            requires (RESIZE_OPERATION != ResizeOperation::UNKNOWN)
        constexpr void helper_resize(const INDEX newCapacity)
            noexcept (noexcept(resize_from_size<RESIZE_OPERATION>(newCapacity, get_size())))
            requires (is_dynamic && !is_offset) {
            resize_from_size<RESIZE_OPERATION>(newCapacity, get_size());
        }

        template<ResizeOperation RESIZE_OPERATION>
            requires (RESIZE_OPERATION != ResizeOperation::UNKNOWN)
        constexpr void resize_from_size(const INDEX newCapacity, const INDEX explicitSize)
            noexcept (concepts::NothrowResizableStorage<Base> && std::is_nothrow_move_constructible_v<T>)
            requires (is_dynamic && !is_offset) {
            require(newCapacity > 0);

            const INDEX targetSize = get_target_size<RESIZE_OPERATION>(newCapacity);

            if constexpr (std::is_trivially_copyable_v<T>) {
                Base::template resize_from_capacity<RESIZE_OPERATION>(newCapacity, explicitSize);
                if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK)
                    set_size(targetSize);
                return;
            }

            T *const newData = ALLOCATOR::allocate(newCapacity);
            T *const oldData = Base::get_data();

            if constexpr (std::is_nothrow_move_constructible_v<T>) {
                if constexpr (RESIZE_OPERATION == ResizeOperation::GROW) {
                    if (explicitSize != 0)
                        reconstruct_range(newData, newData + explicitSize, oldData);
                } else {
                    if (targetSize != 0) // attempting to shrink when get_size() is 0 TODO?
                        reconstruct_range(newData, newData + targetSize, oldData);
                    if (targetSize < explicitSize)
                        destroy_range<Direction::Backward>(oldData + targetSize, oldData + explicitSize);
                    set_size(targetSize);
                }
            } else {
                try {
                    if constexpr (RESIZE_OPERATION == ResizeOperation::GROW) {
                        if (explicitSize != 0)
                            move_construct_range(newData, newData + explicitSize, oldData);
                    } else
                        if (targetSize != 0)
                            move_construct_range(newData, newData + targetSize, oldData);
                } catch (...) {
                    ALLOCATOR::deallocate(newData);
                    throw;
                }

                if (explicitSize != 0)
                    destroy_range<Direction::Backward>(oldData, oldData + explicitSize);
                if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK)
                    set_size(targetSize);
            }

            ALLOCATOR::deallocate(oldData);

            Base::set_data(newData);
            Base::set_capacity(newCapacity);
        }

#pragma endregion

    public:
#pragma region Constructors

        using Base::Base;

        /// @brief Creates a collection with the specified storage capacity.
        constexpr explicit Collection(const INDEX initialCapacity)
            noexcept (noexcept(Base(initialCapacity))) : Base(initialCapacity) {
        }

        /// @brief Creates a collection with a given capacity and fills its storage with a value.
        constexpr Collection(const INDEX initialCapacity, const T &initialValue)
            noexcept (noexcept(Base(initialCapacity, initialValue)))
            : Base(initialCapacity, initialValue), size(initialCapacity) {
        }

        /// @brief Initializes the collection from an initializer list.
        constexpr Collection(std::initializer_list<T> initializerList)
            noexcept (noexcept(Base(initializerList)))
            : Base(initializerList), size(initializerList.size()) {
        }

        /// @brief Initializes the collection from a range beginning at @p begin with @p count elements.
        template<concepts::InputIterator<T> ITERATOR>
        constexpr Collection(ITERATOR begin, const size_t count)
            noexcept (noexcept(Base(begin, count)))
            : Base(begin, count), size(count) {
        }

        /// @brief Initializes the collection from the half-open range [@p begin, @p end).
        template<concepts::InputIterator<T> ITERATOR>
        constexpr Collection(ITERATOR begin, const ITERATOR end)
            noexcept (noexcept(std::distance(begin, end))
                      && noexcept(Collection(begin, std::distance(begin, end))))
            : Collection(begin, std::distance(begin, end)) {
        }

        constexpr Collection(const Collection &other)
            noexcept (noexcept(Base(other)))
            requires (!is_offset && !is_sparse)
            : Base(other), size(other.get_size()) {
        }

#pragma endregion

#pragma region Destructors

        ~Collection() noexcept = default;

        constexpr ~Collection() noexcept
            requires (!is_sparse) {
            if constexpr (!std::is_trivially_destructible_v<T>)
                if (get_size() > 0)
                    empty();
        }

#pragma endregion

#pragma region Methods

#pragma region Checks

        /// @brief Reports whether @p index addresses allocated storage.
        [[nodiscard]] constexpr bool contains_index(const INDEX index) const noexcept {
            return index < Base::get_capacity();
        }

        /// @brief Reports whether @p index is valid for this collection.
        [[nodiscard]] constexpr bool is_valid_index(const INDEX index) const noexcept {
            return contains_index(index);
        }

        /// @brief Reports whether @p index is outside the collection's storage.
        [[nodiscard]] constexpr bool is_invalid_index(const INDEX index) const noexcept {
            return !is_valid_index(index);
        }

        [[nodiscard]] constexpr bool can_add(const INDEX count = 1) const noexcept {
            const INDEX capacity = Base::get_capacity();
            return count <= capacity - get_size();
        }

        /// @brief Reports whether @p count objects can be constructed in the remaining capacity.
        [[nodiscard]] constexpr bool can_emplace(const INDEX count = 1) const noexcept {
            return can_add(count);
        }

        /// @brief Reports whether at least @p count elements are present.
        [[nodiscard]] constexpr bool can_remove(const INDEX count = 1) const noexcept {
            return get_size() >= count;
        }

        /// @brief Reports whether the collection contains no elements.
        [[nodiscard]] constexpr bool is_empty() const noexcept {
            return get_size() == 0;
        }

        /// @brief Reports whether the collection has reached its storage capacity.
        [[nodiscard]] constexpr bool is_full() const noexcept {
            const INDEX capacity = Base::get_capacity();
            return get_size() == capacity;
        }

#pragma endregion

#pragma region Getters

        /// @brief Returns the number of constructed elements.
        [[nodiscard]] constexpr INDEX get_size() const noexcept {
            return size;
        }

#pragma endregion

#pragma region Memory Management

        constexpr void double_capacity()
            noexcept (noexcept(grow(Base::get_capacity() << 1)))
            requires (is_dynamic && !is_offset && !is_sparse) {
            require(Base::get_capacity() > 0);
            grow(Base::get_capacity() << 1);
        }

        constexpr void empty() noexcept
            requires (!is_offset && !is_sparse) {
            require(get_size() > 0);
            const T *data = Base::get_data();
            destroy_range<Direction::Backward>(data, data + get_size());
            set_size(0);
        }

        constexpr void expand(const float ratio = 1.5)
            noexcept (noexcept(grow(Math::ceiling(Base::get_capacity() * ratio))))
            requires (is_dynamic && !is_offset && !is_sparse) {
            require(Base::get_capacity() > 0);
            grow(Math::ceiling(Base::get_capacity() * ratio));
        }

        constexpr void grow(const INDEX newCapacity)
            noexcept (noexcept(helper_resize<ResizeOperation::GROW>(newCapacity)))
            requires (is_dynamic && !is_offset && !is_sparse) {
            helper_resize<ResizeOperation::GROW>(newCapacity);
        }

        constexpr void reserve(const INDEX newCapacity)
            noexcept (noexcept(grow(newCapacity)))
            requires (is_dynamic && !is_offset && !is_sparse) {
            if (newCapacity > Base::get_capacity())
                grow(newCapacity);
        }

        constexpr void resize(const INDEX newCapacity)
            noexcept (noexcept(grow(newCapacity)) && noexcept(shrink(newCapacity)))
            requires (is_dynamic && !is_offset && !is_sparse) {
            const INDEX capacity = Base::get_capacity();
            if (newCapacity > capacity)
                grow(newCapacity);
            else if (newCapacity < capacity)
                shrink(newCapacity);
        }

        constexpr void shrink(const INDEX newCapacity)
            noexcept (noexcept(helper_resize<ResizeOperation::SHRINK>(newCapacity)))
            requires (is_dynamic && !is_offset && !is_sparse) {
            helper_resize<ResizeOperation::SHRINK>(newCapacity);
        }

        constexpr void shrink_to_fit()
            noexcept (concepts::NothrowResizableStorage<Base>)
            requires (is_dynamic && !is_offset && !is_sparse) {
            shrink(get_size());
        }

#pragma endregion

#pragma region Operators

        constexpr Collection &operator=(const Collection &other)
            noexcept (std::is_nothrow_copy_assignable_v<T>
                      && (!is_dynamic || concepts::NothrowResizableAllocator<ALLOCATOR>))
            requires (!is_sparse) {
            const INDEX otherSize = other.get_size();

            const T *const otherData = other.get_data();
            if constexpr (is_dynamic) {
                if (size >= otherSize)
                    std::copy(otherData, otherData + otherSize, Base::get_data());
                else {
                    if (Base::get_capacity() < otherSize)
                        Base::no_move_resize(otherSize);
                    std::copy(otherData, otherData + otherSize, Base::get_data());
                }
            } else
                std::copy(otherData, otherData + otherSize, Base::get_data());

            set_size(otherSize);

            return *this;
        }

        constexpr explicit operator std::span<T>() noexcept {
            return {Base::get_data(), get_size()};
        }

        constexpr explicit operator std::span<const T>() const noexcept {
            return {Base::get_data(), get_size()};
        }

#pragma endregion

#pragma region Setters

        constexpr void fill_to_size(const T &value)
            noexcept (std::is_nothrow_copy_assignable_v<T>) {
            std::fill_n(Base::get_data(), get_size(), value);
        }

        constexpr void set_size(const INDEX newSize) noexcept {
            size = newSize;
        }

#pragma endregion

#pragma region Testing

        [[nodiscard]] static bool run_tests()
            requires (is_dynamic && !is_offset && !is_sparse
                && std::is_nothrow_destructible_v<T>
                && requires { T{1}; { T{1} == T{1} } -> std::convertible_to<bool>; }) {
            Collection collection(8, T{1});
            collection.set_size(8);
            if (collection.get_size() != 8 || !collection.is_full() || collection.can_add()
                || !collection.can_remove(8) || collection.get(0) != T{1})
                return false;

            collection.grow(16);
            if (collection.get_capacity() != 16 || collection.get_size() != 8 || collection.get(7) != T{1})
                return false;
            collection.fill_to_size(T{2});
            collection.resize(12);
            if (collection.get_capacity() != 12 || collection.get_size() != 8 || collection.get(0) != T{2})
                return false;
            collection.shrink(8);
            if (collection.get_capacity() != 8 || collection.get(7) != T{2})
                return false;
            collection.empty();
            if (!collection.is_empty() || collection.get_size() != 0)
                return false;
            collection.reserve(16);
            return collection.get_capacity() == 16 && collection.is_empty();
        }

#pragma endregion

#pragma endregion
    };
}
