#pragma once

#include "Debug.hpp"
#include "../compare.hpp"
#include "../Memory/swap.hpp"

namespace Algorithms::Sorting {

	/// @details Runtime requirement(s): @p end - @p begin >= 2.
	template <bool ASCENDING = true, DSA::concepts::Comparable T>
		requires std::is_swappable_v<T>
	constexpr void comb_sort(T* const begin, T* const end)
		noexcept (std::is_nothrow_swappable_v<T>)
	{
		assert(end - begin >= 2, "'begin'=='end'");

		std::size_t gap = end - begin;
		bool swapped = true;
		while ((gap > 1) | swapped) {
			gap = static_cast<std::size_t>(static_cast<double>(gap) / 1.3);
			if (gap == 0)
				gap = 1;
			
			swapped = false;
			for (T* cursor = begin; cursor + gap < end; ++cursor) {
				if (compare<ASCENDING>(*(cursor + gap), *cursor)) {
					swap(*cursor, *(cursor + gap));
					swapped = true;
				}
			}
		}
	}

}
