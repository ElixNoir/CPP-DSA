#pragma once

#include "../General/Collection.hpp"

namespace DSA {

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

		template <typename U = std::byte>
		[[nodiscard]] constexpr bool can_allocate(const INDEX count = 1) const noexcept {
			return can_allocate_raw(count * sizeof(U), alignof(U));
		}

		template <typename U, typename... ARGS>
		[[nodiscard]] constexpr INDEX allocate(ARGS&&... args)
			noexcept (std::is_nothrow_copy_constructible_v<U>)
		{
			const INDEX index = allocate_raw(sizeof(U), alignof(U));
			if constexpr (ALIGN && std::is_object_v<U>)
				std::construct_at(static_cast<U*>(Base::get_data()), std::forward<ARGS>(args)...);
			else {
				const U value(std::forward<ARGS>(args)...);
				std::memcpy(Base::get_data() + index, &value, sizeof(U));
				Base::size = index + sizeof(U);
			}

			return index;
		}

		template <typename U>
		[[nodiscard]] constexpr INDEX allocate(const U& value)
			noexcept (std::is_nothrow_copy_constructible_v<U>)
		{
			return allocate(value);
		}

		template <typename U>
		[[nodiscard]] constexpr INDEX allocate(U&& value)
			noexcept (std::is_nothrow_move_constructible_v<U>)
		{
			return allocate<std::remove_reference_t<U>>(std::forward<U>(value));
		}

		[[nodiscard]] constexpr bool can_allocate_raw(const INDEX bytes = 1, const INDEX alignment = 1) const noexcept {
			if constexpr (ALIGN) {
				return Base::can_add(bytes
					+ (-reinterpret_cast<std::uintptr_t>(Base::get_data() + Base::get_size())) & (alignment - 1));
			}
			else
				return Base::can_add(bytes);
		}

		[[nodiscard]] constexpr INDEX allocate_raw(const INDEX bytes, const INDEX alignment = 1) noexcept {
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

#pragma endregion

	};

}
