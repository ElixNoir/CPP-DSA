#pragma once

#include "General/Collection.hpp"

namespace DSA {

	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class Stack : public Collection<CONTAINER_POLICY, T_> {
	public:

#pragma region Definitions

		using Base = Collection<CONTAINER_POLICY, T_>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;

		using Self = Stack<CONTAINER_POLICY, T>;

#pragma endregion

#pragma region Constructors & Destructors

		using Base::Base;

#pragma endregion

#pragma region Methods

#pragma region Add, Emplace, & Remove

		constexpr void add(const T& value)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			copy_construct_at(Base::get_data() + Base::get_size(), value);
			++Base::size;
		}

		constexpr void add(T&& value)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			move_construct_at(Base::get_data() + Base::get_size(), value);
			++Base::size;
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void add_many(ITERATOR begin, const INDEX count)
			noexcept (is_move_iterator_v<ITERATOR>
				? std::is_nothrow_move_constructible_v<T>
				: std::is_nothrow_copy_constructible_v<T>)
		{
			if constexpr (is_move_iterator_v<ITERATOR>) {
				T* const address = Base::get_data() + Base::get_size();
				move_construct_range(address, address + count, begin);
				Base::size += count;
			}
			else {
				T* const address = Base::get_data() + Base::get_size();
				copy_construct_range(address, address + count, begin);
				Base::size += count;
			}
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void add_many(ITERATOR begin, const ITERATOR end)
			noexcept (is_move_iterator_v<ITERATOR>
				? std::is_nothrow_move_constructible_v<T>
				: std::is_nothrow_copy_constructible_v<T>)
		{
			add_many(begin, std::distance(begin, end));
		}

		template <typename... ARGUMENTS>
		constexpr void emplace(ARGUMENTS&&... arguments)
			noexcept (std::is_nothrow_constructible_v<T, ARGUMENTS...>)
		{
			construct_at<T>(Base::get_data() + Base::get_size(), std::forward<ARGUMENTS>(arguments)...);
			++Base::size;
		}

		template <typename... ARGUMENTS>
		constexpr void emplace_many(ARGUMENTS&&... arguments, const INDEX count)
			noexcept (std::is_nothrow_constructible_v<T, ARGUMENTS...>)
		{
			T* const data = Base::get_data();
			const INDEX size = Base::get_size();
			for (INDEX index = size; index < count + size; ++index)
				construct_at<T>(data + index, std::forward<ARGUMENTS>(arguments)...);
			Base::set_size(count + size);
		}

		constexpr void remove() noexcept {
			destroy_at(Base::get_data() + --Base::size);
		}

		constexpr void remove_many(const INDEX count) noexcept {
			T* const address = Base::get_data() + Base::get_size();
			destroy_range<Direction::Backward>(address - count, address);
			Base::size -= count;
		}

#pragma endregion

#pragma region Peek, Pop, & Push

		[[nodiscard]] constexpr bool can_peek() const noexcept {
			return !Base::is_empty();
		}

		[[nodiscard]] constexpr T& peek() noexcept {
			return Base::get(Base::get_size() - 1);
		}

		[[nodiscard]] constexpr const T& peek() const noexcept {
			return Base::get(Base::get_size() - 1);
		}

		[[nodiscard]] constexpr T* peek(const INDEX count) noexcept {
			return Base::get_data() + Base::get_size() - count;
		}

		[[nodiscard]] constexpr const T* peek(const INDEX count) const noexcept {
			return Base::get_data() + Base::get_size() - count;
		}

		[[nodiscard]] constexpr bool can_pop(const INDEX count = 1) const noexcept {
			return Base::can_remove(count);
		}

		[[nodiscard]] constexpr T pop() 
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			T* const address = Base::get_data() + --Base::size;
			T data = std::move(*address);
			destroy_at(address);
			return data;
		}

		constexpr void pop_many(T* const destination, const INDEX count)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			T* const address = Base::get_data() + Base::get_size() - count;
			move_construct_range<Direction::Backward>(destination, destination + count, address);
			destroy_range<Direction::Backward>(address, address + count);
			Base::size -= count;
		}

		[[nodiscard]] constexpr bool can_push(const INDEX count = 1) const noexcept {
			return Base::can_add(count);
		}

		constexpr void push(const T& value)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			add(value);
		}

		constexpr void push(T&& value)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			add(value);
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void push_many(ITERATOR begin, const INDEX count)
			noexcept (noexcept(add_many(begin, count)))
		{
			add_many(begin, count);
		}

#pragma endregion

#pragma region Iteration

		template <typename T>
		class StackIterator {
		public:

		#pragma region C++ Iterator Traits

			using iterator_category = std::forward_iterator_tag;
			using value_type = T;
			using difference_type = std::ptrdiff_t;
			using pointer = T*;
			using reference = T&;

		#pragma endregion

		protected:

		#pragma region Properties

			T* address;

		#pragma endregion

		public:

		#pragma region Constructors & Destructors

			explicit StackIterator(T* address) : address(address) {}

		#pragma endregion

		#pragma region Operators

			T& operator*() const noexcept {
				return *address;
			}

			T* operator->() const noexcept {
				return address;
			}

			StackIterator<T>& operator++() noexcept {
				++address;
				return *this;
			}

			StackIterator<T>& operator--() noexcept {
				--address;
				return *this;
			}

			bool operator!=(const StackIterator<T>& other) const noexcept {
				return address != other.address;
			}

		#pragma endregion

		};

		constexpr StackIterator<T> begin() noexcept {
			return StackIterator<T>(Base::get_data());
		}

		constexpr StackIterator<const T> begin() const noexcept {
			return StackIterator<const T>(Base::get_data());
		}

		constexpr StackIterator<T> end() noexcept {
			return StackIterator<T>(Base::get_data() + Base::get_size());
		}

		constexpr StackIterator<const T> end() const noexcept {
			return StackIterator<const T>(Base::get_data() + Base::get_size());
		}

		constexpr StackIterator<T> iterator_at(INDEX index) noexcept {
			return StackIterator<T>(Base::get_data() + index);
		}

		constexpr StackIterator<const T> iterator_at(INDEX index) const noexcept {
			return StackIterator<const T>(Base::get_data() + index);
		}

#pragma endregion

#pragma region Operators

		friend std::ostream& operator<<(std::ostream& ostream, const Stack& t) {
			for (auto& value : t)
				ostream << value << '\n';

			return ostream;
		}

#pragma endregion

#pragma endregion

	};

}
