#pragma once

#include "Debug.hpp"
#include "../compare.hpp"
#include "../Memory/swap.hpp"

namespace Algorithms::Sorting {

	/// @details Runtime requirement(s): @p end - @p begin >= 2.
	template <bool ASCENDING = true, DSA::concepts::Comparable T>
		requires std::is_swappable_v<T>
	constexpr void bubble_sort(T* const begin, T* end)
		noexcept (std::is_nothrow_swappable_v<T>)
	{
		assert(end - begin >= 2, "'begin'=='end'");

		bool swapped;
		do {
			swapped = false;
			for (T* cursor = begin; cursor + 1 < end; ++cursor) {
				if (compare<ASCENDING>(cursor[1], *cursor)) {
					swap(*cursor, cursor[1]);
					swapped = true;
				}
			}
			--end;
		} while (swapped && end - begin > 1);
	}

}
