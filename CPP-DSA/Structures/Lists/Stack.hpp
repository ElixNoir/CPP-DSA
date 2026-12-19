#pragma once

#include "General/Collection.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <ostream>
#include <type_traits>
#include <utility>

namespace DSA {

	/**
	 * @brief A last-in, first-out collection backed by a container storage policy.
	 *
	 * @tparam CONTAINER_POLICY Storage policy used for stack elements.
	 * @tparam T_ Element type; its destructor must not throw.
	 */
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
			require(Base::can_add());
			copy_construct_at(Base::get_data() + Base::get_size(), value);
			Base::set_size(Base::get_size() + 1);
		}

		constexpr void add(T&& value)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(Base::can_add());
			move_construct_at(Base::get_data() + Base::get_size(), std::move(value));
			Base::set_size(Base::get_size() + 1);
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void add_many(ITERATOR begin, const INDEX count)
			noexcept (std::is_nothrow_copy_constructible_v<ITERATOR>
				&& std::is_nothrow_copy_assignable_v<ITERATOR>
				&& noexcept(begin++)
				&& noexcept(++begin)
				&& noexcept(*begin)
				&& (is_move_iterator_v<ITERATOR>
					? std::is_nothrow_move_constructible_v<T>
					: std::is_nothrow_copy_constructible_v<T>))
		{
			require(count > 0);
			require(Base::can_add(count));
			if constexpr (is_move_iterator_v<ITERATOR>) {
				T* const address = Base::get_data() + Base::get_size();
				move_construct_range(address, address + count, begin);
				Base::set_size(Base::get_size() + count);
			}
			else {
				T* const address = Base::get_data() + Base::get_size();
				copy_construct_range(address, address + count, begin);
				Base::set_size(Base::get_size() + count);
			}
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void add_many(ITERATOR begin, const ITERATOR end)
			noexcept (noexcept(std::distance(begin, end))
				&& noexcept(add_many(begin, std::distance(begin, end))))
		{
			add_many(begin, std::distance(begin, end));
		}

		template <typename... ARGUMENTS>
		constexpr void emplace(ARGUMENTS&&... arguments)
			noexcept (std::is_nothrow_constructible_v<T, ARGUMENTS...>)
		{
			require(Base::can_add());
			construct_at<T>(Base::get_data() + Base::get_size(), std::forward<ARGUMENTS>(arguments)...);
			Base::set_size(Base::get_size() + 1);
		}

		template <typename... ARGUMENTS>
		constexpr void emplace_many(const INDEX count, ARGUMENTS&&... arguments)
			noexcept (std::is_nothrow_constructible_v<T, ARGUMENTS...>)
		{
			require(count > 0);
			require(Base::can_add(count));

			T* const data = Base::get_data();
			const INDEX size = Base::get_size();
			INDEX index = size;

			if constexpr (std::is_nothrow_constructible_v<T, ARGUMENTS...>)
				Base::fill_construct_range({ std::forward<ARGUMENTS>(arguments)... }, count + size);
			else {
				try {
					Base::fill_construct_range({ std::forward<ARGUMENTS>(arguments)... }, count + size);
				}
				catch (...) {
					std::destroy(data + size, data + index);
					throw;
				}
			}

			Base::set_size(index);
		}

		constexpr void remove() noexcept {
			require(Base::can_remove());
			const INDEX size = Base::get_size();
			destroy_at(Base::get_data() + size - 1);
			Base::set_size(size - 1);
		}

		constexpr void remove_many(const INDEX count) noexcept {
			require(count > 0);
			require(Base::can_remove(count));
			T* const address = Base::get_data() + Base::get_size();
			std::destroy(address - count, address);
			Base::set_size(Base::get_size() - count);
		}

#pragma endregion

#pragma region Peek, Pop, & Push

		[[nodiscard]] constexpr bool can_peek() const noexcept {
			return !Base::is_empty();
		}

		[[nodiscard]] constexpr T& peek() noexcept {
			require(can_peek());
			return Base::get(Base::get_size() - 1);
		}

		[[nodiscard]] constexpr const T& peek() const noexcept {
			require(can_peek());
			return Base::get(Base::get_size() - 1);
		}

		[[nodiscard]] constexpr T* peek(const INDEX count) noexcept {
			require(Base::can_remove(count));
			T* const data = Base::get_data();
			return data == nullptr ? data : data + Base::get_size() - count;
		}

		[[nodiscard]] constexpr const T* peek(const INDEX count) const noexcept {
			require(Base::can_remove(count));
			const T* const data = Base::get_data();
			return data == nullptr ? data : data + Base::get_size() - count;
		}

		[[nodiscard]] constexpr bool can_pop(const INDEX count = 1) const noexcept {
			return Base::can_remove(count);
		}

		[[nodiscard]] constexpr T pop() 
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(Base::can_remove());
			const INDEX size = Base::get_size();
			T* const address = Base::get_data() + size - 1;
			T data = std::move(*address);
			Memory::destroy_at(address);
			Base::set_size(size - 1);
			return data;
		}

		constexpr void pop_many(T* const destination, const INDEX count)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(count > 0);
			require(Base::can_remove(count));
			T* const address = Base::get_data() + Base::get_size() - count;
			move_construct_range(destination, destination + count, address);
			destroy_range(address, address + count);
			Base::set_size(Base::get_size() - count);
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
			add(std::move(value));
		}

		template <concepts::InputIterator<T> ITERATOR>
		constexpr void push_many(ITERATOR begin, const INDEX count)
			noexcept (noexcept(add_many(begin, count)))
		{
			add_many(begin, count);
		}

#pragma endregion

#pragma region Miscellaneous

		constexpr void sort()
			noexcept (noexcept(std::sort(Base::get_data(), Base::get_data() + Base::get_size()))) {
			if (Base::get_size() > 1)
				std::sort(Base::get_data(), Base::get_data() + Base::get_size());
		}

#pragma endregion

#pragma region Iteration

		/// @brief Pointer-like iterator over elements in the stack.
		template <typename T>
		class StackIterator {
		public:

		#pragma region C++ Iterator Traits

			using iterator_category = std::bidirectional_iterator_tag;
			using value_type = T;
			using difference_type = std::ptrdiff_t;
			using pointer = T*;
			using reference = T&;

		#pragma endregion

		protected:

		#pragma region Properties

			T* address = nullptr;

		#pragma endregion

		public:

		#pragma region Constructors & Destructors

			constexpr StackIterator() noexcept = default;
			constexpr explicit StackIterator(T* address) noexcept : address(address) {}

		#pragma endregion

		#pragma region Operators

			constexpr T& operator*() const noexcept {
				return *address;
			}

			constexpr T* operator->() const noexcept {
				return address;
			}

			constexpr StackIterator& operator++() noexcept {
				++address;
				return *this;
			}

			constexpr StackIterator operator++(int) noexcept {
				StackIterator previous = *this;
				++*this;
				return previous;
			}

			constexpr StackIterator& operator--() noexcept {
				--address;
				return *this;
			}

			constexpr StackIterator operator--(int) noexcept {
				StackIterator previous = *this;
				--*this;
				return previous;
			}

			constexpr bool operator==(const StackIterator& other) const noexcept {
				return address == other.address;
			}

			constexpr bool operator!=(const StackIterator& other) const noexcept {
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

		constexpr StackIterator<T> iterator_at(const INDEX index) noexcept {
			require(index < Base::get_size());
			return StackIterator<T>(Base::get_data() + index);
		}

		constexpr StackIterator<const T> iterator_at(const INDEX index) const noexcept {
			require(index < Base::get_size());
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

#pragma region Testing

		[[nodiscard]] static bool run_tests()
			requires requires { T{ 1 }; { T{ 1 } == T{ 1 } } -> std::convertible_to<bool>; }
		{
			Stack stack;
			if constexpr (Base::is_dynamic)
				stack.grow(8);

			stack.add(T{ 1 });
			stack.emplace(2);
			if (stack.get_size() != 2 || stack.peek() != T{ 2 } || stack.peek(2)[0] != T{ 1 })
				return false;

			stack.remove();
			stack.push(T{ 3 });
			if (stack.pop() != T{ 3 })
				return false;

			const T source[]{ T{ 4 }, T{ 5 } };
			stack.add_many(source, 2);
			if (stack.get_size() != 3 || *stack.begin() != T{ 1 })
				return false;

			std::allocator<T> allocator;
			T* const destination = allocator.allocate(2);
			stack.pop_many(destination, 2);
			const bool poppedValuesMatch = destination[0] == T{ 4 } && destination[1] == T{ 5 };
			std::destroy_n(destination, 2);
			allocator.deallocate(destination, 2);
			if (!poppedValuesMatch)
				return false;

			stack.push_many(source, 2);
			stack.remove_many(2);
			stack.remove();
			if (!stack.is_empty())
				return false;

			if constexpr (Base::is_dynamic) {
				stack.reserve(16);
				stack.resize(12);
				stack.shrink(8);
				if (stack.get_capacity() != 8 || !stack.is_empty())
					return false;
			}
			return true;
		}

#pragma endregion

#pragma endregion

	};

}
