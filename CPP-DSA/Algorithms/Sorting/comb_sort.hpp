#pragma once

#include "../compare.hpp"
#include "../Memory/swap.hpp"

namespace Algorithms::Sorting {

	template <bool ASCENDING = true, DSA::concepts::Comparable T>
		requires std::is_swappable_v<T>
	constexpr void comb_sort(T* const begin, T* const end)
		noexcept (std::is_nothrow_swappable_v<T>)
	{
		std::size_t gap = (end - begin) + 1;
		bool swapped = true;
		while ((gap > 1) | swapped) {
			gap = static_cast<std::size_t>(static_cast<double>(gap) / 1.3);
			if (gap == 0)
				gap = 1;
			swapped = false;
			for (T* cursor = begin; cursor < end - gap; ++cursor) {
				if (compare<ASCENDING>(*cursor, *(cursor + gap))) {
					swap(*cursor, *(cursor + gap));
					swapped = true;
				}
			}
		}
	}

}
