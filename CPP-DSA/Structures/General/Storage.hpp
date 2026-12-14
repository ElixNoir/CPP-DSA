#pragma once

#include "Allocator.hpp"
#include "Iterator.hpp"
#include "../Miscellaneous/StandardAllocator.hpp"
#include "../DSA.hpp"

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
			&& std::is_trivially_move_constructible_v<T>;

	}

	template <std::unsigned_integral INDEX_ = uint32_t, template <typename> typename ALLOCATOR_TEMPLATE_ = StandardAllocator>
	struct HeapStoragePolicy {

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

		template <typename T_>
		class STRUCTURE {
		public:

			using T = T_;
			using ALLOCATOR = ALLOCATOR<T>;
			using INDEX = INDEX_;

			using Self = STRUCTURE;

			constexpr static bool is_dynamic = HeapStoragePolicy::is_dynamic;
			constexpr static INDEX invalid_index = HeapStoragePolicy::invalid_index;
			constexpr static INDEX maximum_capacity = HeapStoragePolicy::maximum_capacity;

		protected:

			std::byte* data = nullptr;

		public:

#pragma region Constructors

			STRUCTURE() noexcept = default;

			constexpr explicit STRUCTURE(const INDEX initialCapacity)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
			{
				assert(initialCapacity > 0, "'initialCapacity'<=0");

				set_data(ALLOCATOR::allocate(initialCapacity));
			}

			constexpr STRUCTURE(const INDEX initialCapacity, const T& initialValue)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>) : STRUCTURE(initialCapacity)
			{
				fill(initialValue, initialCapacity);
			}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const size_t count)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>) : STRUCTURE(count)
			{
				T* const selfData = get_data();
				for (INDEX index = 0; index < count; ++index, ++begin) {
					if constexpr (is_move_iterator_v<ITERATOR>)
						move_construct_at(selfData + index, *begin);
					else
						copy_construct_at(selfData + index, *begin);
				}
			}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const ITERATOR end)
			noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>) : STRUCTURE(begin, std::distance(begin, end)) {}

			constexpr STRUCTURE(std::initializer_list<T> initializerList)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>) : STRUCTURE(initializerList.size())
			{
				if constexpr (std::is_trivially_copyable_v<T>)
					std::memcpy(get_data(), initializerList.data(), initializerList.size() * sizeof(T));
				else {
					set_data(ALLOCATOR::allocate(initializerList.size()));
					T* cursor = get_data();
					for (auto& value : initializerList)
						*(cursor++) = std::move(value);
				}
			}

			STRUCTURE(const STRUCTURE&) = delete;

			constexpr STRUCTURE(const STRUCTURE& other, const INDEX capacity)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
				requires std::is_trivial_v<T>
			{
				set_data(ALLOCATOR::allocate(capacity));
				std::memcpy(get_data(), other.get_data(), capacity);
			}

#pragma endregion

#pragma region Destructors

			constexpr ~STRUCTURE() noexcept {
				assert(get_data() != nullptr, "'data'==nullptr");
				ALLOCATOR::deallocate(get_data());
			}

#pragma endregion

#pragma region Methods

#pragma region Getters

			[[nodiscard]] constexpr T* get_data() noexcept {
				return reinterpret_cast<T*>(data);
			}

			[[nodiscard]] constexpr const T* get_data() const noexcept {
				return reinterpret_cast<const T*>(data);
			}

			[[nodiscard]] constexpr std::byte* get_raw_data() noexcept {
				return data;
			}

			[[nodiscard]] constexpr const std::byte* get_raw_data() const noexcept {
				return data;
			}

			[[nodiscard]] constexpr T& get(INDEX index) noexcept {
				return get_data()[index];
			}

			[[nodiscard]] constexpr const T& get(INDEX index) const noexcept {
				return get_data()[index];
			}
			
#pragma endregion

#pragma region Operators

			STRUCTURE& operator=(const STRUCTURE&) = delete;

			[[nodiscard]] constexpr T& operator[](INDEX index) noexcept {
				return get_data()[index];
			}

			[[nodiscard]] constexpr const T& operator[](INDEX index) const noexcept {
				return get_data()[index];
			}

#pragma endregion

#pragma region Setters

			constexpr void set_data(std::byte* const newData) noexcept {
				data = newData;
			}

			constexpr void set_data(T* const newData) noexcept
				requires (!std::same_as<std::remove_cv_t<T>, std::byte>)
			{
				data = reinterpret_cast<std::byte*>(const_cast<std::remove_cv_t<T>*>(newData));
			}

			constexpr void fill(const T& value, const INDEX count) noexcept {
				std::fill_n(get_data(), count, value);
			}

			constexpr void fill(const T& value, const INDEX count, const INDEX begin) noexcept {
				std::fill_n(get_data() + begin, count, value);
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

#pragma endregion

		};

	};

	template <size_t CAPACITY, std::unsigned_integral INDEX_ = smallest_uint_t<CAPACITY>>
	struct InlineStoragePolicy {

		using INDEX = INDEX_;

		template <concepts::AllocatorConfiguration Configuration>
		using ALLOCATOR_TEMPLATE = StandardAllocator<Configuration>;

		template <typename T>
		using ALLOCATOR = void;

		using Self = InlineStoragePolicy;

		constexpr static bool is_dynamic = false;
		constexpr static INDEX invalid_index = std::numeric_limits<INDEX>::max();
		constexpr static INDEX maximum_capacity = CAPACITY;

		template <typename T_, size_t ALIGNMENT = alignof(T_)>
		class STRUCTURE {
		public:

			using ALLOCATOR = void;
			using INDEX = INDEX_;
			using T = T_;

			using Self = STRUCTURE<T>;

			constexpr static bool is_dynamic = InlineStoragePolicy::is_dynamic;
			constexpr static INDEX invalid_index = InlineStoragePolicy::invalid_index;
			constexpr static INDEX maximum_capacity = InlineStoragePolicy::maximum_capacity;

		protected:

			alignas(ALIGNMENT) std::byte data[CAPACITY * sizeof(T)];

		public:

#pragma region Constructors

			STRUCTURE() noexcept = default;

			constexpr explicit STRUCTURE(const INDEX) noexcept {}

			constexpr STRUCTURE(const INDEX initialCapacity, const T& initialValue) noexcept {
				fill(initialValue, initialCapacity);
			}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const size_t count) noexcept {
				T* const selfData = get_data();
				for (INDEX index = 0; index < count; ++index, ++begin) {
					if constexpr (is_move_iterator_v<ITERATOR>)
						move_construct_at(selfData + index, *begin);
					else
						copy_construct_at(selfData + index, *begin);
				}
			}

			template <concepts::InputIterator<T> ITERATOR>
			constexpr STRUCTURE(ITERATOR begin, const ITERATOR end) noexcept : STRUCTURE(begin, std::distance(begin, end)) {}

			constexpr STRUCTURE(std::initializer_list<T> initializerList)
				noexcept (concepts::NothrowResizableAllocator<ALLOCATOR>)
			{
				if constexpr (std::is_trivially_copyable_v<T>)
					std::memcpy(get_data(), initializerList.data(), initializerList.size() * sizeof(T));
				else {
					T* cursor = get_data();
					for (auto& value : initializerList)
						*(cursor++) = std::move(value);
				}
			}

#pragma endregion

#pragma region Methods

#pragma region Checks

			[[nodiscard]] constexpr bool contains_index(INDEX index) const noexcept {
				return index < get_capacity();
			}

#pragma endregion

#pragma region Getters

			[[nodiscard]] constexpr static INDEX get_capacity() noexcept {
				return CAPACITY;
			}

			[[nodiscard]] constexpr T* get_data() noexcept {
				return reinterpret_cast<T*>(data);
			}

			[[nodiscard]] constexpr const T* get_data() const noexcept {
				return reinterpret_cast<const T*>(data);
			}

			[[nodiscard]] constexpr std::byte* get_raw_data() noexcept {
				return data;
			}

			[[nodiscard]] constexpr const std::byte* get_raw_data() const noexcept {
				return data;
			}

			[[nodiscard]] constexpr T& get(INDEX index) noexcept {
				return get_data()[index];
			}

			[[nodiscard]] constexpr const T& get(INDEX index) const noexcept {
				return get_data()[index];
			}

#pragma endregion

#pragma region Operators

			[[nodiscard]] constexpr T& operator[](INDEX index) noexcept {
				return get_data()[index];
			}

			[[nodiscard]] constexpr const T& operator[](INDEX index) const noexcept {
				return get_data()[index];
			}

#pragma endregion

#pragma region Setters

			constexpr void fill(const T& value, const INDEX count) noexcept {
				std::fill_n(get_data(), count, value);
			}

			constexpr void fill(const T& value, const INDEX count, const INDEX begin) noexcept {
				std::fill_n(get_data() + begin, count, value);
			}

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

#pragma endregion

		};

	};

}
