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

		explicit constexpr KeyValuePair(KEY newKey) : key(newKey) {}
		constexpr KeyValuePair(KEY newKey, VALUE newValue) : key(newKey), value(newValue) {}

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

		explicit constexpr KeyValuePair(KEY newKey) : key(newKey) {}

#pragma region Methods

		[[nodiscard]] constexpr auto hash() const noexcept {
			return Algorithms::hash(key);
		}

#pragma endregion

	};

}
