#pragma once

#include "Storage.hpp"

#include <algorithm>

namespace DSA {

	namespace concepts {

		template <typename T>
		concept ContainerDerivation = requires(T t) {

			{ T::is_offset } -> std::same_as<const bool&>;

		};

		template <typename T>
		concept Container = Storage<T> && HasCapacity<T>;

		template <typename T>
		concept ContainerPolicy = StoragePolicy<T>;

		template <typename T>
		concept DynamicContainer = DynamicStorage<T> && HasCapacity<T>;

		template <typename T>
		concept ResizableContainer = DynamicContainer<T> && requires(T t, size_t newCapacity) {

			{ t.resize(newCapacity) };

		};

	}

	/// @brief Describes the direction of a storage resize.
	enum class ResizeOperation {

		GROW,
		SHRINK,
		UNKNOWN

	};

	struct ContainerDerivation {

		constexpr static bool is_offset = false;

	};

	/// @brief Adds capacity management to a storage policy.
	template <concepts::StoragePolicy STORAGE_POLICY>
	struct ContainerPolicy;

	template <concepts::DynamicStoragePolicy STORAGE_POLICY>
	struct ContainerPolicy<STORAGE_POLICY> : public STORAGE_POLICY {

		template <typename T_, typename D = ContainerDerivation>
		class STRUCTURE : public STORAGE_POLICY::template STRUCTURE<T_> {
		public:

#pragma region Definitions

			using Base = STORAGE_POLICY::template STRUCTURE<T_>;
			using typename Base::ALLOCATOR;
			using typename Base::INDEX;
			using typename Base::T;

			using Self = STRUCTURE;

			constexpr static bool is_dynamic = Base::is_dynamic;
			constexpr static INDEX maximum_capacity = Base::maximum_capacity;

			constexpr static bool is_offset = D::is_offset;

#pragma endregion

		protected:

#pragma region Properties

			INDEX capacity = 0;

#pragma endregion

#pragma region Methods

			template <ResizeOperation RESIZE_OPERATION>
			constexpr void helper_resize(const INDEX newCapacity)
				noexcept (noexcept(resize_from_capacity<RESIZE_OPERATION>(newCapacity, get_capacity())))
				requires (is_dynamic && !is_offset && std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T>)
			{
				resize_from_capacity<RESIZE_OPERATION>(newCapacity, get_capacity());
			}

			template <ResizeOperation RESIZE_OPERATION = ResizeOperation::UNKNOWN>
			constexpr void resize_from_capacity(const INDEX newCapacity, const INDEX explicitCapacity)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR> && std::is_nothrow_copy_assignable_v<T>)
				requires (is_dynamic && !is_offset)
			{
				require(newCapacity > 0);
				require(explicitCapacity > 0); // use no_move_resize instead
				require(Base::has_data()); // use no_move_resize instead

				T* const oldData = Base::get_data();
				if constexpr (concepts::ReallocatableStorage<Base>) {
					if (oldData != nullptr)
						Base::set_data(ALLOCATOR::reallocate(oldData, newCapacity));
					else
						Base::set_data(ALLOCATOR::allocate(newCapacity));
				}
				else {
					T* const newData = ALLOCATOR::allocate(newCapacity);

					if constexpr (std::is_nothrow_move_constructible_v<T>) {
						if constexpr (RESIZE_OPERATION == ResizeOperation::GROW)
							std::uninitialized_move_n(oldData, explicitCapacity, newData);
						else if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK)
							std::uninitialized_move_n(oldData, newCapacity, newData);
						else {
							if (newCapacity > explicitCapacity)
								std::uninitialized_move_n(oldData, explicitCapacity, newData);
							else if (newCapacity < explicitCapacity)
								std::uninitialized_move_n(oldData, newCapacity, newData);
						}
					} else {
						try {
							if constexpr (RESIZE_OPERATION == ResizeOperation::GROW)
								std::uninitialized_move_n(oldData, explicitCapacity, newData);
							else if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK)
								std::uninitialized_move_n(oldData, newCapacity, newData);
							else {
								if (newCapacity > explicitCapacity)
									std::uninitialized_move_n(oldData, explicitCapacity, newData);
								else if (newCapacity < explicitCapacity)
									std::uninitialized_move_n(oldData, newCapacity, newData);
							}
						} catch (...) {
							ALLOCATOR::deallocate(newData);
							throw;
						}
					}

					std::destroy_n(oldData, explicitCapacity);
					ALLOCATOR::deallocate(oldData);
					Base::set_data(newData);
				}
				set_capacity(newCapacity);
			}

#pragma endregion

		public:

#pragma region Constructors

			using Base::Base;

			constexpr explicit STRUCTURE(const INDEX initialCapacity)
				noexcept (noexcept(Base(initialCapacity)))
			: Base(initialCapacity), capacity(initialCapacity) {}

			constexpr explicit STRUCTURE(const INDEX initialCapacity, const T& initialValue)
				noexcept (noexcept(Base(initialCapacity, initialValue)))
			: Base(initialCapacity, initialValue), capacity(initialCapacity) {}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const size_t count)
				noexcept (noexcept(Base(begin, count))) : Base(begin, count), capacity(count) {}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const ITERATOR end)
				noexcept (noexcept(STRUCTURE(begin, std::distance(begin, end))))
				: STRUCTURE(begin, std::distance(begin, end)) {}

			constexpr STRUCTURE(std::initializer_list<T> initializerList)
				noexcept (noexcept(Base(initializerList)))
				requires (!is_offset)
			: Base(initializerList), capacity(initializerList.size()) {}

			constexpr STRUCTURE(const STRUCTURE& other)
				noexcept (concepts::NothrowResizableStorage<Base> && std::is_nothrow_copy_assignable_v<T>)
				requires (is_dynamic && !is_offset && std::is_copy_assignable_v<T>)
			: Base(other.get_capacity()), capacity(other.get_capacity()) {
				const T* const otherData = other.get_data();
				std::copy_n(otherData, get_capacity(), Base::get_data());
			}

			constexpr STRUCTURE(const STRUCTURE& other)
				noexcept (std::is_nothrow_copy_assignable_v<T>)
				requires (!is_dynamic && !is_offset && std::is_copy_assignable_v<T>)
			{
				const T* const otherData = other.get_data();
				std::copy_n(otherData, get_capacity(), Base::get_data());
			}

#pragma endregion

#pragma region Assignment

			constexpr STRUCTURE& operator=(const STRUCTURE& other)
				noexcept (concepts::NothrowResizableStorage<Base> && std::is_nothrow_copy_assignable_v<T>)
				requires (!is_offset)
			{
				const INDEX otherCapacity = other.get_capacity();
				const T* const otherData = other.get_data();
				if constexpr (is_dynamic) {
					if (capacity >= otherCapacity)
						std::copy_n(otherData, otherCapacity, Base::get_data());
					else {
						no_move_resize(otherCapacity);
						std::copy_n(otherData, otherCapacity, Base::get_data());
					}

					set_capacity(otherCapacity);
				}
				else
					std::copy_n(otherData, otherCapacity, Base::get_data());

				return *this;
			}

#pragma endregion

#pragma region Methods

#pragma region Checks

			[[nodiscard]] constexpr bool contains_index(const INDEX index) const noexcept {
				return index < get_capacity();
			}

			[[nodiscard]] constexpr bool is_invalid_index(const INDEX index) const noexcept {
				return !is_valid_index(index);
			}

			[[nodiscard]] constexpr bool is_valid_index(const INDEX index) const noexcept {
				return contains_index(index);
			}

#pragma endregion

#pragma region Getters

			[[nodiscard]] constexpr INDEX get_capacity() const noexcept {
				return capacity;
			}

#pragma endregion

#pragma region Memory Management

			constexpr void double_capacity()
				noexcept (noexcept(grow(capacity << 1)))
				requires (!is_offset && std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T>)
			{
				grow(capacity << 1);
			}

			constexpr void expand(const float ratio = 1.5)
				noexcept (noexcept(grow(Math::ceiling(capacity * ratio))))
				requires (!is_offset && std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T>)
			{
				grow(Math::ceiling(capacity * ratio));
			}

			constexpr void grow(const INDEX newCapacity)
				noexcept (noexcept(helper_resize<ResizeOperation::GROW>(newCapacity)))
				requires (!is_offset && std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T>)
			{
				helper_resize<ResizeOperation::GROW>(newCapacity);
			}

			constexpr void no_move_resize(const INDEX newCapacity)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
			{
				if constexpr (concepts::ReallocatableAllocator<ALLOCATOR>)
					Base::set_data(ALLOCATOR::reallocate(Base::get_data(), newCapacity));
				else {
					ALLOCATOR::deallocate(Base::get_data());
					Base::set_data(ALLOCATOR::allocate(newCapacity));
				}
				set_capacity(newCapacity);
			}

			constexpr void reserve(const INDEX newCapacity)
				noexcept (noexcept(grow(newCapacity)))
				requires (!is_offset && std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T>)
			{
				if (newCapacity > capacity)
					grow(newCapacity);
			}

			constexpr void resize(const INDEX newCapacity)
				noexcept (noexcept(helper_resize<ResizeOperation::GROW>(newCapacity))
					&& noexcept(helper_resize<ResizeOperation::SHRINK>(newCapacity)))
				requires (!is_offset && std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T>)
			{
				if (newCapacity > capacity)
					helper_resize<ResizeOperation::GROW>(newCapacity);
				else if (newCapacity < capacity)
					helper_resize<ResizeOperation::SHRINK>(newCapacity);
			}

			constexpr void shrink(const INDEX newCapacity)
				noexcept (noexcept(helper_resize<ResizeOperation::SHRINK>(newCapacity)))
				requires (!is_offset && std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T>)
			{
				helper_resize<ResizeOperation::SHRINK>(newCapacity);
			}

#pragma endregion

#pragma region Setters

			constexpr void set_capacity(const INDEX newCapacity) noexcept
				requires is_dynamic
			{
				capacity = newCapacity;
			}

			constexpr void fill_to_capacity(const T& value) noexcept (std::is_nothrow_copy_assignable_v<T>) {
				std::fill_n(Base::get_data(), get_capacity(), value);
			}

			constexpr void one() noexcept {
				Base::one(get_capacity(), 0);
			}

			constexpr void one_raw() noexcept {
				Base::one_raw(get_capacity());
			}

			constexpr void zero() noexcept {
				Base::zero(get_capacity(), 0);
			}

			constexpr void zero_raw() noexcept {
				Base::zero_raw(get_capacity());
			}

#pragma endregion

#pragma region Operators

			[[nodiscard]] constexpr T& operator[](const INDEX index) noexcept {
				require(is_valid_index(index));
				return Base::get(index);
			}

			[[nodiscard]] constexpr const T& operator[](const INDEX index) const noexcept {
				require(is_valid_index(index));
				return Base::get(index);
			}

#pragma endregion

#pragma region Testing

			[[nodiscard]] static bool run_tests()
				requires (is_dynamic && std::is_trivially_copyable_v<T>
					&& std::is_default_constructible_v<T> && requires { T{ 1 }; { T{ 1 } == T{ 1 } } -> std::convertible_to<bool>; })
			{
				STRUCTURE storage(8, T{ 1 });
				if (storage.get_capacity() != 8 || storage.get_data()[0] != T{ 1 })
					return false;
				storage.grow(16);
				storage.fill_to_capacity(T{ 2 });
				if (storage.get_capacity() != 16 || storage.get_data()[15] != T{ 2 })
					return false;
				storage.resize(12);
				if (storage.get_capacity() != 12 || storage.get_data()[0] != T{ 2 })
					return false;
				storage.shrink(8);
				return storage.get_capacity() == 8 && storage.get_data()[7] == T{ 2 };
			}

#pragma endregion

#pragma endregion

		};

	};

	template <concepts::StaticStoragePolicy STORAGE_POLICY>
	struct ContainerPolicy<STORAGE_POLICY> : public STORAGE_POLICY {};

}