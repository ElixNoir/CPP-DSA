#pragma once

#include <algorithm>
#include <cstddef>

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

	/// @brief Repeats an initialized first element to fill the remaining range.
	/// @details Runtime requirement(s): *(@p destination + (0...@p count)) is not undefined behavior.
	/// @details Runtime suggestion(s): @p end - @p begin >= 2.
	template <typename T>
	constexpr void repeat(T* const destination, const size_t count) noexcept
		requires std::is_trivially_copyable_v<T>
	{
		size_t written = 1;
		while (written < count) {
			const size_t copyCount = written < count - written ? written : count - written;
			std::copy_n(reinterpret_cast<const std::byte*>(destination), copyCount * sizeof(T),
				reinterpret_cast<std::byte*>(destination + written));
			written += copyCount;
		}
	}

	/// @brief Fills @p count elements with @p data, then repeats the first element's representation.
	/// @details Runtime requirement(s): *(@p destination + (0...@p count)) is not undefined behavior, count >= 1.
	/// @details Runtime suggestion(s): @p end - @p begin >= 2.
	template <typename T>
	constexpr void repeat(T* const destination, const size_t count, const T& data) noexcept
		requires std::is_trivially_copyable_v<T>
	{
		require(count >= 1);

		if (destination != &data)
			std::copy_n(reinterpret_cast<const std::byte*>(std::addressof(data)), sizeof(T),
				reinterpret_cast<std::byte*>(destination));
		repeat(destination, count);
	}

}
