#pragma once

#include "../Miscellaneous/Bitmask.hpp"

#include <array>

namespace DSA {

	template <std::unsigned_integral T_ = uintmax_t>
	class HierarchicalBitset2 {
	public:

#pragma region Definitions

		using INDEX = uint16_t;
		using T = T_;

		constexpr static INDEX bit_count = Bitmask<T>::bit_count;
		constexpr static INDEX bit_shift = Bitmask<T>::bit_shift;
		constexpr static INDEX invalid_index = bit_count << bit_shift;

#pragma endregion

	protected:

#pragma region Properties

		Bitmask<T> root{ 0 };
		std::array<Bitmask<T>, bit_count> layer1{};

#pragma endregion

	public:

#pragma region Methods

#pragma region Contains, Find, Reset, & Set

		[[nodiscard]] constexpr bool contains(const INDEX index) const noexcept {
			require(index < invalid_index);
			return layer1[index >> bit_shift].get(index & (bit_count - 1)) != 0;
		}

		[[nodiscard]] constexpr INDEX find_next_one(const INDEX start) const noexcept {
			require(start < invalid_index);
			const INDEX index = root.next_trailing_one(start >> bit_shift);
			const INDEX index1 = layer1[index].next_trailing_one();
			return (index << bit_shift) + index1;
		}

		constexpr void reset(const INDEX index) noexcept {
			const INDEX convertedIndex = index >> bit_shift;
			layer1[convertedIndex].reset(index & (bit_count - 1));
			if (layer1[convertedIndex] == 0)
				root.reset(convertedIndex);
		}

		constexpr void set(const INDEX index) noexcept {
			const INDEX convertedIndex = index >> bit_shift;
			root.set(convertedIndex);
			layer1[convertedIndex].set(index & (bit_count - 1));
		}

#pragma endregion

#pragma region Testing

		[[nodiscard]] static bool run_tests() {
			HierarchicalBitset2 bitset;
			constexpr INDEX first = 3;
			constexpr INDEX second = bit_count + 5;
			constexpr INDEX last = invalid_index - 1;
			bitset.set(first);
			bitset.set(second);
			bitset.set(last);
			if (bitset.contains(first) == 0 || bitset.contains(second) == 0 || bitset.contains(last) == 0
				|| bitset.find_next_one(0) != first || bitset.find_next_one(first + 1) != second
				|| bitset.find_next_one(second + 1) != last)
				return false;

			bitset.reset(second);
			if (bitset.contains(second) != 0 || bitset.find_next_one(first + 1) != last)
				return false;
			bitset.reset(first);
			bitset.reset(last);
			return bitset.contains(first) == 0 && bitset.contains(last) == 0;
		}

#pragma endregion

#pragma endregion

	};

}