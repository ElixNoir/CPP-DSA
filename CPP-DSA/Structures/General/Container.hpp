#pragma once

#include "Storage.hpp"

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

	enum class ResizeOperation {

		GROW,
		SHRINK,
		UNKNOWN

	};

	struct ContainerDerivation {

		constexpr static bool is_offset = false;

	};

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

			template <ResizeOperation RESIZE_OPERATION = ResizeOperation::UNKNOWN>
			constexpr void helper_resize(const INDEX newCapacity)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
				requires (is_dynamic && !is_offset && std::is_trivially_copyable_v<T>)
			{
				resize_from_capacity<RESIZE_OPERATION>(newCapacity, Base::get_capacity());
			}

			template <ResizeOperation RESIZE_OPERATION = ResizeOperation::UNKNOWN>
			constexpr void resize_from_capacity(const INDEX newCapacity, const INDEX explicitCapacity)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
				requires (is_dynamic && !is_offset && std::is_trivially_copyable_v<T>)
			{
				T* const oldData = Base::get_data();
				if constexpr (concepts::ReallocatableAllocator<ALLOCATOR>)
					Base::set_data(ALLOCATOR::reallocate(oldData, newCapacity));
				else {
					T* const newData = ALLOCATOR::allocate(newCapacity);

					if constexpr (RESIZE_OPERATION == ResizeOperation::GROW) {
						assert(explicitCapacity != 0, "'explicitCapacity'==0");
						std::memcpy(newData, oldData, explicitCapacity * sizeof(T));
					}
					else if constexpr (RESIZE_OPERATION == ResizeOperation::SHRINK) {
						assert(newCapacity != 0, "'newCapacity'==0");
						std::memcpy(newData, oldData, newCapacity * sizeof(T));
					}
					else {
						if (newCapacity >= explicitCapacity) {
							assert(explicitCapacity != 0, "'explicitCapacity'==0");
							std::memcpy(newData, oldData, explicitCapacity * sizeof(T));
						}
						else {
							assert(newCapacity != 0, "'newCapacity'==0");
							std::memcpy(newData, oldData, newCapacity * sizeof(T));
						}
					}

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
				noexcept (concepts::NothrowResizableStorage<Base>)
			: Base(initialCapacity), capacity(initialCapacity) {}

			constexpr explicit STRUCTURE(const INDEX initialCapacity, const T& initialValue)
				noexcept (concepts::NothrowResizableStorage<Base>)
			: Base(initialCapacity, initialValue), capacity(initialCapacity) {}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const size_t count) noexcept : Base(begin, count), capacity(count) {}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const ITERATOR end) noexcept : STRUCTURE(begin, std::distance(begin, end)) {}

			constexpr STRUCTURE(std::initializer_list<T> initializerList) noexcept
				requires (!is_offset)
			: Base(initializerList), capacity(initializerList.size()) {}

			constexpr STRUCTURE(const STRUCTURE& other)
				noexcept (concepts::NothrowResizableStorage<Base>)
				requires (is_dynamic && !is_offset)
			: Base(other.get_capacity()), capacity(other.get_capacity()) {
				const T* const otherData = other.get_data();
				std::copy(otherData, otherData + get_capacity(), Base::get_data());
			}

			constexpr STRUCTURE(const STRUCTURE& other)
				noexcept (concepts::NothrowResizableStorage<Base>)
				requires (!is_dynamic && !is_offset)
			{
				const T* const otherData = other.get_data();
				std::copy(otherData, otherData + get_capacity(), Base::get_data());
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
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
				requires (!is_offset && std::is_trivially_copyable_v<T>)
			{
				grow(capacity << 1);
			}

			constexpr void expand(const float ratio = 1.5)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
				requires (!is_offset && std::is_trivially_copyable_v<T>)
			{
				grow(Math::ceiling(capacity * ratio));
			}

			constexpr void grow(const INDEX newCapacity)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
				requires (!is_offset && std::is_trivially_copyable_v<T>)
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
			}

			constexpr void reserve(const INDEX newCapacity)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
				requires (!is_offset && std::is_trivially_copyable_v<T>)
			{
				if (newCapacity > capacity)
					grow(newCapacity);
			}

			template <ResizeOperation RESIZE_OPERATION = ResizeOperation::UNKNOWN>
			constexpr void resize(const INDEX newCapacity)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
				requires (!is_offset && std::is_trivially_copyable_v<T>)
			{
				helper_resize<RESIZE_OPERATION>(newCapacity);
			}

			constexpr void shrink(const INDEX newCapacity)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
				requires (!is_offset && std::is_trivially_copyable_v<T>)
			{
				helper_resize<ResizeOperation::SHRINK>(newCapacity);
			}

#pragma endregion

#pragma region Setters

			constexpr void set_capacity(INDEX newCapacity) noexcept
				requires is_dynamic
			{
				capacity = newCapacity;
			}

			constexpr void fill_to_capacity(const T& value) noexcept {
				return std::fill_n(Base::get_data(), Base::get_capacity(), value);
			}

			constexpr void one() noexcept {
				Base::one(get_capacity());
			}

			constexpr void one_raw() noexcept {
				Base::one_raw(get_capacity());
			}

			constexpr void zero() noexcept {
				Base::zero(get_capacity());
			}

			constexpr void zero_raw() noexcept {
				Base::zero_raw(get_capacity());
			}

#pragma endregion

#pragma region Operators

			STRUCTURE& operator=(const STRUCTURE& other)
				noexcept (concepts::NothrowResizableStorage<Base>)
				requires (!is_offset)
			{
				const INDEX otherCapacity = other.get_capacity();
				const T* const otherData = other.get_data();
				if constexpr (is_dynamic) {
					if (capacity >= otherCapacity)
						std::copy(otherData, otherData + otherCapacity, Base::get_data());
					else {
						Base::no_move_resize(otherCapacity);
						std::copy(otherData, otherData + otherCapacity, Base::get_data());
					}

					set_capacity(otherCapacity);
				}
				else
					std::copy(otherData, otherData + otherCapacity, Base::get_data());

				return *this;
			}

#pragma endregion

#pragma endregion

		};

	};

	template <concepts::StaticStoragePolicy STORAGE_POLICY>
	struct ContainerPolicy<STORAGE_POLICY> : public STORAGE_POLICY {};

}