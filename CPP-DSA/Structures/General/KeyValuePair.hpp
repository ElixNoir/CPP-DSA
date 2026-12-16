#pragma once
#include "hash.hpp"

namespace DSA {

	namespace concepts {

		template <typename T>
		concept KeyValuePair = requires(T t) {

			typename T::KEY;
			typename T::VALUE;

			t.key;
			t.value;

		};

	}

	/// @brief Stores a key and an optional mapped value in one object.
	template <typename KEY_, typename VALUE_>
	struct KeyValuePair {

#pragma region Definitions

		using KEY = KEY_;
		using VALUE = VALUE_;

#pragma endregion

#pragma region Properties

		KEY key;
		[[no_unique_address]] VALUE value;

#pragma endregion

#pragma region Constructors

		constexpr explicit KeyValuePair(const KEY& newKey) noexcept(std::is_nothrow_copy_constructible_v<KEY>) : key(newKey) {}
		constexpr explicit KeyValuePair(KEY&& newKey) noexcept(std::is_nothrow_move_constructible_v<KEY>) : key(std::move(newKey)) {}
		constexpr KeyValuePair(const KEY& newKey, const VALUE& newValue)
			noexcept (std::is_nothrow_copy_constructible_v<KEY> && std::is_nothrow_copy_constructible_v<VALUE>)
			: key(newKey), value(newValue) {}
		constexpr KeyValuePair(KEY&& newKey, VALUE&& newValue)
			noexcept (std::is_nothrow_move_constructible_v<KEY> && std::is_nothrow_move_constructible_v<VALUE>)
			: key(std::move(newKey)), value(std::move(newValue)) {}

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr auto hash() const noexcept {
			return Algorithms::hash(key);
		}

#pragma endregion

	};

	template <typename KEY_>
	struct KeyValuePair<KEY_, void> {

#pragma region Definitions

		using KEY = KEY_;
		using VALUE = void;

#pragma endregion

#pragma region Properties

		KEY key;

#pragma endregion

#pragma region Constructors

		constexpr explicit KeyValuePair(const KEY& newKey) noexcept(std::is_nothrow_copy_constructible_v<KEY>) : key(newKey) {}
		constexpr explicit KeyValuePair(KEY&& newKey) noexcept(std::is_nothrow_move_constructible_v<KEY>) : key(std::move(newKey)) {}

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr auto hash() const noexcept {
			return Algorithms::hash(key);
		}

#pragma endregion

	};

}
