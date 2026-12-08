#pragma once

#include "../compare.hpp"
#include "../Memory/swap.hpp"

namespace Algorithms::Sorting {

	/// @details Runtime requirements(s): *(@p begin...@p end) is not undefined behavior
	/// @details Runtime suggestion(s): @p end - @p begin >= 2.
	template <bool ASCENDING = true, DSA::concepts::Comparable T>
		requires std::is_swappable_v<T>
	constexpr void selection_sort(T* begin, const T* const end)
		noexcept (std::is_nothrow_swappable_v<T>)
	{
		for (; begin < end; ++begin) {
			T* minimumPointer = begin;

			T* cursor = begin + 1;
			for (; cursor < end; ++cursor)
				if (compare<ASCENDING>(*cursor, *minimumPointer))
					minimumPointer = cursor;
			
			if (minimumPointer != begin)
				swap(*begin, *minimumPointer);
		}
	}

}
