#pragma once

#include "../General/Container.hpp"

#include <algorithm>

namespace DSA {

	/**
	 * @brief A contiguous sequence with a movable gap for efficient nearby insertions and removals.
	 *
	 * @tparam CONTAINER_POLICY Storage policy used for the elements.
	 * @tparam T_ Element type; its destructor must not throw.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T_>
		requires std::is_nothrow_destructible_v<T_>
	class GapBuffer : public CONTAINER_POLICY::template STRUCTURE<T_> {
	public:

#pragma region Definitions

		using Base = CONTAINER_POLICY::template STRUCTURE<T_>;
		using typename Base::ALLOCATOR;
		using typename Base::INDEX;
		using typename Base::T;

		constexpr static bool is_dynamic = Base::is_dynamic;

#pragma endregion

	protected:

#pragma region Properties

		INDEX end = 0;
		INDEX start = 0;

#pragma endregion

#pragma region Methods

		template <ResizeOperation RESIZE_OPERATION>
			requires (RESIZE_OPERATION != ResizeOperation::UNKNOWN)
		constexpr void helper_resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>
				&& (!concepts::ReallocatableStorage<Base> || !std::is_trivially_copyable_v<T>
					|| std::is_nothrow_copy_assignable_v<T>))
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			const INDEX rightSize = capacity - end;

			if constexpr (concepts::ReallocatableStorage<Base>
				&& std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T>) {
				if (newCapacity != 0) {
					T* const newData = ALLOCATOR::reallocate(Base::get_data(), newCapacity);
					if (!newData)
						return;

					const INDEX newEnd = newCapacity - rightSize;

					for (INDEX index = 0; index < rightSize; ++index)
						std::copy_n(newData + capacity - index - 1, 1, newData + newCapacity - index - 1);

					Base::set_data(newData);
					end = newEnd;
					Base::set_capacity(newCapacity);

					return;
				}
			}

			if (newCapacity == 0) {
				require(get_size() == 0);
				ALLOCATOR::deallocate(Base::get_data());
				Base::set_data(static_cast<T*>(nullptr));
				Base::set_capacity(0);
				start = 0;
				end = 0;
				return;
			}

			T* const oldData = Base::get_data();
			T* const newData = ALLOCATOR::allocate(newCapacity);

			if constexpr (std::is_nothrow_move_constructible_v<T>) {
				reconstruct_range(
					newData,
					newData + start,
					oldData
				);
				reconstruct_range(
					newData + newCapacity - rightSize,
					newData + newCapacity,
					oldData + end
				);
			}
			else {
				try {
					move_construct_range(
						newData,
						newData + start,
						oldData
					);
				}
				catch (...) {
					ALLOCATOR::deallocate(newData);
					throw;
				}

				try {
					move_construct_range(
						newData + newCapacity - rightSize,
						newData + newCapacity,
						oldData + end
					);
				}
				catch (...) {
					destroy_range(newData, newData + start);
					ALLOCATOR::deallocate(newData);
					throw;
				}

				destroy_range(oldData, oldData + start);
				destroy_range(oldData + end, oldData + capacity);
			}

			ALLOCATOR::deallocate(oldData);

			Base::set_data(newData);
			end = newCapacity - rightSize;
			Base::set_capacity(newCapacity);
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		using Base::Base;

		~GapBuffer() noexcept = default;

		constexpr ~GapBuffer() noexcept
			requires (!std::is_trivially_destructible_v<T>)
		{
			destroy();
		}

		constexpr void destroy() noexcept {
			if constexpr (!std::is_trivially_destructible_v<T>) {
				const INDEX capacity = Base::get_capacity();
				T* const data = Base::get_data();
				destroy_range(data, data + start);
				destroy_range(data + end, data + capacity);
			}
		}

#pragma endregion

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr INDEX get_gap_size() const noexcept {
			return end - start;
		}

		[[nodiscard]] constexpr INDEX get_size() const noexcept {
			return Base::get_capacity() - get_gap_size();
		}

#pragma endregion

#pragma region Checks

		[[nodiscard]] constexpr bool is_empty() const noexcept {
			return get_size() == 0;
		}

		[[nodiscard]] constexpr bool is_full() const noexcept {
			return get_gap_size() == 0;
		}

#pragma endregion

#pragma region Add & Remove

		[[nodiscard]] constexpr bool can_add(const INDEX count = 1) const noexcept {
			return get_gap_size() >= count;
		}

		constexpr void add(const T& data)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			require(can_add());
			copy_construct_at(Base::get_data() + start, data);
			++start;
		}

		constexpr void add(T&& data)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(can_add());
			move_construct_at(Base::get_data() + start, data);
			++start;
		}

		constexpr void add_copy_construct_many(const T* source, const INDEX count)
			noexcept (std::is_nothrow_copy_constructible_v<T>)
		{
			require(can_add(count));
			T* const data = Base::get_data() + start;
			copy_construct_range(data, data + count, source);
			start += count;
		}

		constexpr void add_move_construct_many(const T* source, const INDEX count)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(can_add(count));
			T* const data = Base::get_data() + start;
			move_construct_range(data, data + count, source);
			start += count;
		}

		[[nodiscard]] constexpr bool can_remove(const INDEX count = 1) const noexcept {
			return get_size() >= count;
		}

		constexpr void remove_end() noexcept {
			require(can_remove());
			T* const data = Base::get_data() + end;
			destroy_range(data, data + 1);
			++end;
		}

		constexpr void remove_end_many(const INDEX count) noexcept {
			require(can_remove(count));
			T* const data = Base::get_data() + end;
			destroy_range(data, data + count);
			end += count;
		}

		constexpr void remove_start() noexcept {
			require(can_remove());
			T* const data = Base::get_data() + start;
			destroy_range(data - 1, data);
			--start;
		}

		constexpr void remove_start_many(const INDEX count) noexcept {
			require(can_remove(count));
			T* const data = Base::get_data() + start;
			destroy_range(data - count, data);
			start -= count;
		}

#pragma endregion

#pragma region Back, Forward, & Position

		constexpr void back(const INDEX position)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(position <= start);
			require(position <= get_size());
			T* const data = Base::get_data();

			const INDEX shift = start - position;
			if (shift == 0)
				return;

			if constexpr (std::is_nothrow_move_constructible_v<T>) {
				start -= shift;
				end -= shift;
				reconstruct_range<Direction::Backward>(
					data + end,
					data + end + shift,
					data + start
				);
			}
			else {
				move_construct_range<Direction::Backward>(
					data + end - shift,
					data + end,
					data + start - shift
				);
				destroy_range(data + start - shift, data + start);
				start -= shift;
				end -= shift;
			}
		}

		constexpr void forward(const INDEX position)
			noexcept (std::is_nothrow_move_constructible_v<T>)
		{
			require(position >= start);
			require(position <= get_size());
			T* const data = Base::get_data();

			const INDEX shift = position - start;
			if (shift == 0)
				return;

			if constexpr (std::is_nothrow_move_constructible_v<T>) {
				reconstruct_range<Direction::Forward>(
					data + start,
					data + start + shift,
					data + end
				);
			}
			else {
				move_construct_range<Direction::Forward>(
					data + start,
					data + start + shift,
					data + end
				);
				destroy_range(data + end, data + end + shift);
			}

			start += shift;
			end += shift;
		}

		constexpr void position(const INDEX position)
			noexcept (noexcept(back(position)) && noexcept(forward(position)))
		{
			if (position < start)
				back(position);
			else if (position > start)
				forward(position);
		}

#pragma endregion

#pragma region Memory Management

		constexpr void double_capacity()
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Base::get_capacity() << 1);
		}

		constexpr void expand(const float ratio = 1.5)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			require(Base::get_capacity() > 0);
			grow(Math::ceiling(Base::get_capacity() * ratio));
		}

		constexpr void grow(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			helper_resize<ResizeOperation::GROW>(newCapacity);
		}

		constexpr void reserve(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			if (newCapacity > Base::get_capacity())
				grow(newCapacity);
		}

		constexpr void resize(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			const INDEX capacity = Base::get_capacity();
			if (newCapacity > capacity)
				grow(newCapacity);
			else if (newCapacity < capacity)
				shrink(newCapacity);
		}

		constexpr void shrink(const INDEX newCapacity)
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			helper_resize<ResizeOperation::SHRINK>(newCapacity);
		}

		constexpr void shrink_to_fit()
			noexcept (concepts::NothrowResizableStorage<Base>)
			requires is_dynamic
		{
			shrink(get_size());
		}

#pragma endregion

		[[nodiscard]] static bool run_tests()
			requires (is_dynamic && requires { T{ 1 }; { T{ 1 } == T{ 1 } } -> std::convertible_to<bool>; })
		{
			GapBuffer buffer;
			buffer.grow(8);
			buffer.add(T{ 1 });
			buffer.add(T{ 2 });
			buffer.back(1);
			buffer.add(T{ 3 });
			buffer.forward(3);
			if (buffer.get_size() != 3 || buffer.get_gap_size() != 5)
				return false;

			buffer.remove_start();
			buffer.back(1);
			buffer.remove_end();
			buffer.remove_start();
			if (!buffer.is_empty() || buffer.get_gap_size() != 8)
				return false;

			const T source[]{ T{ 4 }, T{ 5 } };
			buffer.add_copy_construct_many(source, 2);
			buffer.remove_start_many(2);
			buffer.add_move_construct_many(source, 2);
			buffer.back(1);
			buffer.remove_end_many(1);
			buffer.remove_start();
			if (!buffer.is_empty())
				return false;

			buffer.reserve(16);
			buffer.resize(12);
			if (buffer.get_size() != 0 || buffer.get_gap_size() != 12)
				return false;
			buffer.shrink_to_fit();
			return buffer.get_capacity() == 0 && buffer.get_gap_size() == 0;
		}

#pragma endregion

	};

}
