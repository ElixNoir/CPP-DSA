#pragma once

#include "../General/Collection.hpp"

#include <algorithm>

namespace DSA {

	/// @brief Monotonically allocates aligned objects or raw bytes from a collection's storage.
	template <concepts::ContainerPolicy CONTAINER_POLICY, bool ALIGN = true>
	class BumpArena : public Collection<CONTAINER_POLICY, std::byte> {
	public:

		using Base = Collection<CONTAINER_POLICY, std::byte>;
		using typename Base::INDEX;
		using typename Base::T;

		constexpr static INDEX invalid_index = Base::maximum_capacity;

#pragma region Constructors

		BumpArena() noexcept = default;

#pragma endregion

#pragma region Methods

		/// @brief Tests whether the requested number of objects fits in the remaining arena.
		template <typename U = std::byte>
		[[nodiscard]] constexpr bool can_allocate(const INDEX count = 1) const noexcept {
			return can_allocate_raw(count * sizeof(U), alignof(U));
		}

		/// @brief Allocates and constructs an object, returning its byte offset.
		template <typename U, typename... ARGS>
		[[nodiscard]] constexpr INDEX allocate(ARGS&&... args)
			noexcept (std::is_nothrow_constructible_v<U, ARGS...>)
		{
			const INDEX index = allocate_raw(sizeof(U), alignof(U));
			if constexpr (ALIGN && std::is_object_v<U>)
				std::construct_at(reinterpret_cast<U*>(Base::get_data() + index), std::forward<ARGS>(args)...);
			else {
				static_assert(std::is_trivially_copyable_v<U>);
				const U value(std::forward<ARGS>(args)...);
				std::copy_n(reinterpret_cast<const std::byte*>(std::addressof(value)), sizeof(U), Base::get_data() + index);
				Base::size = index + sizeof(U);
			}

			return index;
		}

		/// @brief Allocates a copy of @p value.
		template <typename U>
		[[nodiscard]] constexpr INDEX allocate(const U& value)
			noexcept (noexcept(allocate<U, const U&>(value)))
		{
			return allocate<U, const U&>(value);
		}

		/// @brief Allocates an object by moving @p value into the arena.
		template <typename U>
		[[nodiscard]] constexpr INDEX allocate(U&& value)
			noexcept (noexcept(allocate<std::remove_reference_t<U>, U>(std::forward<U>(value))))
		{
			return allocate<std::remove_reference_t<U>, U>(std::forward<U>(value));
		}

		/// @brief Tests whether @p bytes can be allocated with the requested alignment.
		[[nodiscard]] constexpr bool can_allocate_raw(const INDEX bytes = 1, const INDEX alignment = 1) const noexcept {
			if constexpr (ALIGN) {
				return Base::can_add(bytes
					+ ((-reinterpret_cast<std::uintptr_t>(Base::get_data() + Base::get_size())) & (alignment - 1)));
			}
			else
				return Base::can_add(bytes);
		}

		/// @brief Reserves raw bytes and returns their starting byte offset.
		[[nodiscard]] constexpr INDEX allocate_raw(const INDEX bytes, const INDEX alignment = 1) noexcept {
			require(can_allocate_raw(bytes, alignment));
			const INDEX size = Base::get_size();

			INDEX padding;
			if constexpr (ALIGN)
				padding = static_cast<INDEX>((-reinterpret_cast<std::uintptr_t>(Base::get_data() + size)) & (alignment - 1));
			else
				padding = 0;

			const INDEX index = size + padding;

			Base::size = index + bytes;

			return index;
		}

		template <typename VALUE = int>
		[[nodiscard]] static bool run_tests()
			requires (Base::is_dynamic && std::is_nothrow_destructible_v<VALUE>
				&& requires { VALUE{ 1 }; { VALUE{ 1 } == VALUE{ 1 } } -> std::convertible_to<bool>; })
		{
			BumpArena arena;
			arena.grow(128);
			const INDEX integerIndex = arena.allocate<int>(42);
			const INDEX valueIndex = arena.allocate<VALUE>(1);
			auto* const value = reinterpret_cast<VALUE*>(arena.get_data() + valueIndex);
			if (*reinterpret_cast<int*>(arena.get_data() + integerIndex) != 42
				|| *value != VALUE{ 1 }
				|| reinterpret_cast<std::uintptr_t>(value) % alignof(VALUE) != 0
				|| !arena.can_allocate_raw(8, 8))
				return false;

			destroy_at(value);
			const INDEX rawIndex = arena.allocate_raw(8, 8);
			return rawIndex % 8 == 0 && arena.get_size() >= rawIndex + 8;
		}

#pragma endregion

	};

}
