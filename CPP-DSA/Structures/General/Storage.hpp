#pragma once

#include "Allocator.hpp"
#include "Iterator.hpp"
#include "../Miscellaneous/StandardAllocator.hpp"
#include "../DSA.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace DSA {

	namespace concepts {

		template <typename T>
		concept Storage = requires(T t, typename T::INDEX index) {

			typename T::INDEX;
			typename T::T;

			{ T::is_dynamic } -> std::same_as<const bool&>;
			{ T::invalid_index } -> std::convertible_to<size_t>;
			{ T::maximum_capacity } -> std::convertible_to<size_t>;

			{ t.get(index) } -> std::same_as<typename T::T&>;
			{ std::as_const(t).get(index) } -> std::same_as<const typename T::T&>;
			{ t.get_data() } -> std::same_as<typename T::T*>;
			{ std::as_const(t).get_data() } -> std::same_as<const typename T::T*>;
			{ t.get_raw_data() } -> std::same_as<std::byte*>;
			{ std::as_const(t).get_raw_data() } -> std::same_as<const std::byte*>;

		};

		template <typename T>
		concept DynamicStorage = Storage<T> && requires(T t) {

			requires T::is_dynamic == true;

		};

		template <typename T>
		concept StaticStorage = Storage<T> && requires(T t) {

			requires T::is_dynamic == false;

		};

		template <typename T, typename U = T>
		concept StoragePolicy = requires(T t) {

			typename T::INDEX;
			typename T::template STRUCTURE<U>;

			{ T::is_dynamic } -> std::same_as<const bool&>;
			{ T::invalid_index } -> std::convertible_to<size_t>;
			{ T::maximum_capacity } -> std::convertible_to<size_t>;

		};

		template <typename T, typename U = T>
		concept DynamicStoragePolicy = StoragePolicy<T, U> && requires(T t) {

			requires T::is_dynamic == true;

		};

		template <typename T, typename U = T>
		concept StaticStoragePolicy = StoragePolicy<T, U> && requires(T t) {

			requires T::is_dynamic == false;

		};

		template <typename T>
		concept NothrowResizableStorage = DynamicStorage<T>
			&& NothrowResizableAllocator<typename T::ALLOCATOR>
			&& std::is_nothrow_move_constructible_v<typename T::T>;

		template <typename T>
		concept ReallocatableStorage = DynamicStorage<T>
			&& ReallocatableAllocator<typename T::ALLOCATOR>
			&& std::is_trivially_move_constructible_v<typename T::T>;

	}

	template <typename DERIVED, typename T, std::unsigned_integral INDEX>
	struct StorageOperations {

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr T* get_data() noexcept {
			return reinterpret_cast<T*>(get_raw_data());
		}

		[[nodiscard]] constexpr const T* get_data() const noexcept {
			return reinterpret_cast<const T*>(get_raw_data());
		}

		[[nodiscard]] constexpr std::byte* get_raw_data() noexcept {
			return static_cast<DERIVED*>(this)->data;
		}

		[[nodiscard]] constexpr const std::byte* get_raw_data() const noexcept {
			return static_cast<const DERIVED*>(this)->data;
		}

		[[nodiscard]] constexpr T& get(const INDEX index) noexcept {
			return get_data()[index];
		}

		[[nodiscard]] constexpr const T& get(const INDEX index) const noexcept {
			return get_data()[index];
		}

#pragma endregion

#pragma region Setters

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void assign_range(ITERATOR begin, const size_t count)
		noexcept (is_move_iterator_v<ITERATOR>
			? noexcept(move_assign_range(begin, count))
			: noexcept(copy_assign_range(begin, count)))
		{
			if constexpr (is_move_iterator_v<ITERATOR>)
				move_assign_range(begin, count);
			else
				copy_assign_range(begin, count);
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void construct_range(ITERATOR begin, const size_t count)
		noexcept (is_move_iterator_v<ITERATOR>
			? noexcept(move_construct_range(begin, count))
			: noexcept(copy_construct_range(begin, count)))
		{
			if constexpr (is_move_iterator_v<ITERATOR>)
				move_construct_range(begin, count);
			else
				copy_construct_range(begin, count);
		}

		template <std::input_iterator INPUT_ITERATOR>
		constexpr void copy_assign_range(INPUT_ITERATOR begin, const INDEX count)
			noexcept (noexcept(std::copy_n(begin, count, get_data()))) {
			std::copy_n(begin, count, get_data());
		}

		template <std::input_iterator INPUT_ITERATOR>
		constexpr void copy_assign_range(INPUT_ITERATOR begin, INPUT_ITERATOR end)
			noexcept (noexcept(std::copy(begin, end, get_data()))) {
			std::copy(begin, end, get_data());
		}

		template <std::input_iterator INPUT_ITERATOR>
		constexpr void copy_construct_range(INPUT_ITERATOR begin, const INDEX count)
			noexcept (noexcept(std::uninitialized_copy_n(begin, count, get_data()))) {
			std::uninitialized_copy_n(begin, count, get_data());
		}

		template <std::input_iterator INPUT_ITERATOR>
		constexpr void copy_construct_range(INPUT_ITERATOR begin, INPUT_ITERATOR end)
			noexcept (noexcept(std::uninitialized_copy(begin, end, get_data()))) {
			std::uninitialized_copy(begin, end, get_data());
		}

		template <std::input_iterator INPUT_ITERATOR>
		constexpr void move_assign_range(INPUT_ITERATOR begin, const INDEX count)
			noexcept (noexcept(std::move(begin, count, get_data()))) {
			std::copy_n(std::make_move_iterator(begin), count, get_data());
		}

		template <std::input_iterator INPUT_ITERATOR>
		constexpr void move_assign_range(INPUT_ITERATOR begin, INPUT_ITERATOR end)
			noexcept (noexcept(std::move(begin, end, get_data()))) {
			std::move(begin, end, get_data());
		}

		template <std::input_iterator INPUT_ITERATOR>
		constexpr void move_construct_range(INPUT_ITERATOR begin, const INDEX count)
			noexcept (noexcept(std::uninitialized_move_n(begin, count, get_data()))) {
			std::uninitialized_move_n(begin, count, get_data());
		}

		template <std::input_iterator INPUT_ITERATOR>
		constexpr void move_construct_range(INPUT_ITERATOR begin, INPUT_ITERATOR end)
			noexcept (noexcept(std::uninitialized_move(begin, end, get_data()))) {
			std::uninitialized_move(begin, end, get_data());
		}

		template <std::input_iterator INPUT_ITERATOR>
		constexpr void reconstruct_range(INPUT_ITERATOR begin, INPUT_ITERATOR end)
			noexcept (noexcept(std::uninitialized_move(begin, end, get_data()))) {
			std::uninitialized_move(begin, end, get_data());
			std::destroy(begin, end);
		}

		template <std::input_iterator INPUT_ITERATOR>
		constexpr void reconstruct_range(INPUT_ITERATOR begin, const INDEX count)
			noexcept (noexcept(std::uninitialized_move_n(begin, count, get_data()))) {
			std::uninitialized_move_n(begin, count, get_data());
			std::destroy_n(begin, count);
		}

		constexpr void fill_assign(const T &value, const INDEX count)
			noexcept (std::is_nothrow_copy_assignable_v<T>) {
			std::fill_n(get_data(), count, value);
		}

		constexpr void fill_assign(const T &value, const INDEX count, const INDEX begin)
			noexcept (std::is_nothrow_copy_assignable_v<T>) {
			std::fill_n(get_data() + begin, count, value);
		}

		constexpr void fill_construct(const T &value, const INDEX count)
			noexcept (std::is_nothrow_copy_constructible_v<T>) {
			std::uninitialized_fill_n(get_data(), count, value);
		}

		constexpr void fill_construct(const T &value, const INDEX count, const INDEX begin)
			noexcept (std::is_nothrow_copy_constructible_v<T>) {
			std::uninitialized_fill_n(get_data() + begin, count, value);
		}

		constexpr void one(const INDEX count) noexcept {
			std::memset(get_raw_data(), 0xFF, count * sizeof(T));
		}

		constexpr void one(const INDEX count, const INDEX begin) noexcept {
			std::memset(get_raw_data() + begin, 0xFF, count * sizeof(T));
		}

		constexpr void one_raw(const size_t count) noexcept {
			std::memset(get_raw_data(), 0xFF, count);
		}

		constexpr void one_raw(const size_t count, const INDEX begin) noexcept {
			std::memset(get_raw_data() + begin, 0xFF, count);
		}

		constexpr void zero(const INDEX count) noexcept {
			std::memset(get_raw_data(), 0, count * sizeof(T));
		}

		constexpr void zero(const INDEX count, const INDEX begin) noexcept {
			std::memset(get_raw_data() + begin, 0, count * sizeof(T));
		}

		constexpr void zero_raw(const size_t count) noexcept {
			std::memset(get_raw_data(), 0, count);
		}

		constexpr void zero_raw(const size_t count, const INDEX begin) noexcept {
			std::memset(get_raw_data() + begin, 0, count);
		}

#pragma endregion

#pragma region Operators

		[[nodiscard]] constexpr T& operator[](const INDEX index) noexcept {
			return get_data()[index];
		}

		[[nodiscard]] constexpr const T& operator[](const INDEX index) const noexcept {
			return get_data()[index];
		}

#pragma endregion

#pragma endregion

	};

	template <std::unsigned_integral INDEX_ = uint32_t, template <typename> typename ALLOCATOR_TEMPLATE_ = StandardAllocator>
	struct HeapStoragePolicy {

#pragma region Definitions

		using INDEX = INDEX_;

		template <concepts::AllocatorConfiguration Configuration>
		using ALLOCATOR_TEMPLATE = ALLOCATOR_TEMPLATE_<Configuration>;

		template <typename T>
		using ALLOCATOR = ALLOCATOR_TEMPLATE<
			AllocatorConfiguration<T, INDEX>
		>;

		using Self = HeapStoragePolicy;

		constexpr static bool is_dynamic = true;
		constexpr static INDEX invalid_index = std::numeric_limits<INDEX>::max();
		constexpr static INDEX maximum_capacity = std::numeric_limits<INDEX>::max();

#pragma endregion

		template <typename T_>
		class STRUCTURE : public StorageOperations<STRUCTURE<T_>, T_, INDEX> {
		public:

#pragma region Definitions

			using T = T_;
			using ALLOCATOR = ALLOCATOR<T>;
			using INDEX = INDEX_;
			using Base = StorageOperations<STRUCTURE, T_, INDEX>;

			using Self = STRUCTURE;

			constexpr static bool is_dynamic = HeapStoragePolicy::is_dynamic;
			constexpr static INDEX invalid_index = HeapStoragePolicy::invalid_index;
			constexpr static INDEX maximum_capacity = HeapStoragePolicy::maximum_capacity;

			friend struct StorageOperations<STRUCTURE, T_, INDEX>;

#pragma endregion

		protected:

#pragma region Properties

			std::byte* data = nullptr;

#pragma endregion

		public:

#pragma region Constructors

			STRUCTURE() noexcept = default;

			constexpr explicit STRUCTURE(const INDEX initialCapacity)
			noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>) {
				require(initialCapacity > 0);
				set_data(ALLOCATOR::allocate(initialCapacity));
			}

			constexpr STRUCTURE(const INDEX initialCapacity, const T& initialValue)
			noexcept (noexcept(STRUCTURE(initialCapacity))
				&& noexcept(Base::fill_construct(initialValue, initialCapacity)))
			: STRUCTURE(initialCapacity) {
				Base::fill_construct(initialValue, initialCapacity);
			}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const size_t count)
			noexcept (noexcept(STRUCTURE(count)) && noexcept(Base::construct_range(begin, count)))
			: STRUCTURE(count) {
				Base::construct_range(begin, count);
			}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const ITERATOR end)
			noexcept (noexcept(std::distance(begin, end))
				&& noexcept(STRUCTURE(begin, std::distance(begin, end))))
			: STRUCTURE(begin, std::distance(begin, end)) {}

			constexpr STRUCTURE(std::initializer_list<T> initializerList)
			noexcept (noexcept(STRUCTURE(initializerList.size()))
				&& noexcept(Base::copy_construct_range(initializerList.begin(), initializerList.end())))
			: STRUCTURE(initializerList.size()) {
				Base::copy_construct_range(initializerList.begin(), initializerList.end());
			}

			STRUCTURE(const STRUCTURE&) = delete;

			constexpr STRUCTURE(const STRUCTURE& other, const INDEX capacity)
			noexcept (noexcept(STRUCTURE(capacity))
				&& noexcept(Base::copy_construct_range(other.get_data(), capacity)))
			: STRUCTURE(capacity) {
				Base::copy_construct_range(other.get_data(), capacity);
			}

#pragma endregion

#pragma region Destructors

			constexpr ~STRUCTURE() noexcept {
				ALLOCATOR::deallocate(Base::get_data());
			}

#pragma endregion

#pragma region Assignment

			STRUCTURE& operator=(const STRUCTURE&) = delete;

#pragma endregion

#pragma region Methods

#pragma region Checks

			[[nodiscard]] constexpr bool has_data() const noexcept {
				return Base::get_data() != nullptr;
			}

#pragma endregion

#pragma region Setters

			constexpr void set_data(std::byte* const newData) noexcept {
				data = newData;
			}

			constexpr void set_data(T* const newData) noexcept
			requires (!std::same_as<std::remove_cv_t<T>, std::byte>) {
				data = reinterpret_cast<std::byte*>(const_cast<std::remove_cv_t<T>*>(newData));
			}

#pragma endregion

#pragma endregion

		};

	};

	template <size_t CAPACITY, std::unsigned_integral INDEX_ = smallest_uint_t<CAPACITY>>
	struct InlineStoragePolicy {

#pragma region Definitions

		using INDEX = INDEX_;

		template <concepts::AllocatorConfiguration Configuration>
		using ALLOCATOR_TEMPLATE = StandardAllocator<Configuration>;

		template <typename T>
		using ALLOCATOR = void;

		using Self = InlineStoragePolicy;

		constexpr static bool is_dynamic = false;
		constexpr static INDEX invalid_index = std::numeric_limits<INDEX>::max();
		constexpr static INDEX maximum_capacity = CAPACITY;

#pragma endregion

		template <typename T_, size_t ALIGNMENT = alignof(T_)>
		class STRUCTURE : public StorageOperations<STRUCTURE<T_, ALIGNMENT>, T_, INDEX> {
		public:

#pragma region Definitions

			using ALLOCATOR = void;
			using INDEX = INDEX_;
			using T = T_;
			using Base = StorageOperations<STRUCTURE, T_, INDEX>;

			using Self = STRUCTURE;

			constexpr static bool is_dynamic = InlineStoragePolicy::is_dynamic;
			constexpr static INDEX invalid_index = InlineStoragePolicy::invalid_index;
			constexpr static INDEX maximum_capacity = InlineStoragePolicy::maximum_capacity;

			friend struct StorageOperations<STRUCTURE, T_, INDEX>;

#pragma endregion

		protected:

#pragma region Properties

			alignas(ALIGNMENT) std::byte data[CAPACITY * sizeof(T)];

#pragma endregion

		public:

#pragma region Constructors

			STRUCTURE() noexcept = default;

			constexpr explicit STRUCTURE(const INDEX initialCapacity) noexcept {
				require(initialCapacity <= CAPACITY);
			}

			constexpr STRUCTURE(const INDEX initialCapacity, const T& initialValue)
			noexcept (noexcept(STRUCTURE(initialCapacity))
				&& noexcept(Base::fill_construct(initialValue, initialCapacity)))
			: STRUCTURE(initialCapacity) {
				Base::fill_construct(initialValue, initialCapacity);
			}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const size_t count)
			noexcept (noexcept(STRUCTURE(count)) && noexcept(Base::construct_range(begin, count)))
			: STRUCTURE(count) {
				Base::construct_range(begin, count);
			}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const ITERATOR end)
			noexcept (noexcept(std::distance(begin, end))
				&& noexcept(STRUCTURE(begin, std::distance(begin, end))))
			: STRUCTURE(begin, std::distance(begin, end)) {}

			constexpr STRUCTURE(std::initializer_list<T> initializerList)
			noexcept (noexcept(STRUCTURE(initializerList.size()))
				&& noexcept(Base::copy_construct_range(initializerList.begin(), initializerList.end())))
			: STRUCTURE(initializerList.size()) {
				Base::copy_construct_range(initializerList.begin(), initializerList.end());
			}

#pragma endregion

#pragma region Methods

#pragma region Checks

			[[nodiscard]] constexpr bool contains_index(const INDEX index) const noexcept {
				return index < get_capacity();
			}

			[[nodiscard]] constexpr static bool has_data() noexcept {
				return true;
			}

#pragma endregion

#pragma region Getters

			[[nodiscard]] constexpr static INDEX get_capacity() noexcept {
				return CAPACITY;
			}

#pragma endregion

#pragma region Setters

			constexpr void one() noexcept {
				one(get_capacity());
			}

			constexpr void one_raw() noexcept {
				one_raw(get_capacity());
			}

			constexpr void zero() noexcept {
				zero(get_capacity());
			}

			constexpr void zero_raw() noexcept {
				zero_raw(get_capacity());
			}

#pragma endregion

#pragma endregion

		};

	};

}
