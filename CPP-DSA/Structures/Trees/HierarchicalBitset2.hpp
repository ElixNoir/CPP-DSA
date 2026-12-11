#pragma once

#include "../Miscellaneous/Bitmask.hpp"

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

		Bitmask<T> root{};
		Bitmask<T> layer1[bit_count]{};

#pragma endregion

	public:

#pragma region Methods

#pragma region Contains, Find, Reset, & Set

		[[nodiscard]] constexpr INDEX contains(const INDEX index) noexcept {
			return layer1[index >> bit_shift].get_bit_at(index & (bit_count - 1));
		}

		[[nodiscard]] constexpr INDEX find_next_one(const INDEX start) const noexcept {
			const INDEX index = root.next_trailing_one(start >> bit_shift);
			const INDEX index1 = layer1[index].next_trailing_one();
			return (index << bit_shift) + index1;
		}

		constexpr void reset(const INDEX index) noexcept {
			const INDEX convertedIndex = index >> bit_shift;
			Bitmask<>& layer1Bitmask = layer1[convertedIndex];
			layer1Bitmask.reset(index & (bit_count - 1));
			if (layer1Bitmask.count_ones() == 0)
				root.reset_bit_at(convertedIndex);
		}

		constexpr void set(const INDEX index) noexcept {
			const INDEX convertedIndex = index >> bit_shift;
			root.set_bit_at(convertedIndex);
			layer1[convertedIndex].set_bit_at(index & (bit_count - 1));
		}

#pragma endregion

#pragma endregion

	};

}