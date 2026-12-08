#pragma once

#include <cstring>

#include "Debug.hpp"

namespace Algorithms {

	template <typename T>
	constexpr void repeat(T* const begin, const T* const end) noexcept
		requires std::is_trivially_copyable_v<T>
	{
		if (begin == end)
			return;
		repeat(begin, static_cast<size_t>(end - begin));
	}

	template <typename T>
	constexpr void repeat(T* const begin, const T* const end, const T& data) noexcept
		requires std::is_trivially_copyable_v<T>
	{
		if (begin == end)
			return;
		repeat(begin, static_cast<size_t>(end - begin), data);
	}

	/// @details Runtime requirement(s): *(@p destination + (0...@p count)) is not undefined behavior
	/// @details Runtime suggestion(s): @p end - @p begin >= 2.
	template <typename T>
	constexpr void repeat(T* const destination, const size_t count) noexcept
		requires std::is_trivially_copyable_v<T>
	{
		size_t written = 1;
		while (written < count) {
			const size_t copyCount = written < count - written ? written : count - written;
			std::memcpy(destination + written, destination, copyCount * sizeof(T));
			written += copyCount;
		}
	}

	/// @details Runtime requirement(s): *(@p destination + (0...@p count)) is not undefined behavior, count >= 1
	/// @details Runtime suggestion(s): @p end - @p begin >= 2.
	template <typename T>
	constexpr void repeat(T* const destination, const size_t count, const T& data) noexcept
		requires std::is_trivially_copyable_v<T>
	{
		assert(count >= 1, "'count'==0");

		if (destination != &data)
			std::memmove(destination, &data, sizeof(T));
		repeat(destination, count);
	}

}
