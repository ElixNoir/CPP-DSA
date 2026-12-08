#pragma once

#include "../../Structures/General/Comparable.hpp"
#include "../Memory/swap.hpp"
#include "../../Structures/Generators/Random/PseudoRandomNumberGenerator.hpp"

namespace Algorithms::Selection {

	template <DSA::concepts::Comparable T, DSA::concepts::PseudoRandomNumberGenerator RANDOM_NUMBER_GENERATOR>
		requires std::is_swappable_v<T>
	[[nodiscard]] constexpr T quick_select(T* data, size_t left, size_t right, const size_t k, RANDOM_NUMBER_GENERATOR& randomNumberGenerator)
		noexcept (std::is_nothrow_swappable_v<T>)
	{
		while (true) {
			if (left == right)
				return data[left];

			const size_t range = right - left + 1;
			const size_t pivotIndex = left + randomNumberGenerator.next_u64() % range;
			swap(data[pivotIndex], data[right]);

			size_t partitionIndex = left;
			for (size_t index = left; index < right; ++index) {
				if (data[index] < data[right]) {
					swap(data[index], data[partitionIndex]);
					++partitionIndex;
				}
			}
			swap(data[partitionIndex], data[right]);

			if (k == partitionIndex)
				return data[k];

			if (k < partitionIndex)
				right = partitionIndex - 1;
			else
				left = partitionIndex + 1;
		}
	}

}
