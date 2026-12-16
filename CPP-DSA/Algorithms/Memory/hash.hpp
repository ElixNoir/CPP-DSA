#pragma once

#include <array>

#include "Bitwise.hpp"
#include "General/Hashable.hpp"
#include "General/Iterator.hpp"
#include "Utilities/Traits.hpp"

#include <bit>
#include <cstdint>

namespace Algorithms {

	template <DSA::concepts::Hashable T>
	[[nodiscard]] constexpr auto hash(const T& value)
		noexcept (noexcept(value.hash()))
	{
		return value.hash();
	}

	template <DSA::concepts::Hashable T>
	[[nodiscard]] constexpr auto hash(const T& value, const uintmax_t seed)
		noexcept (noexcept(value.hash()))
	{
		return seed ^ value.hash();
	}

	template <typename T, typename ITERATOR>
		requires (DSA::concepts::InputIterator<ITERATOR, T>)
	[[nodiscard]] constexpr auto hash_pointer(ITERATOR begin, const ITERATOR end)
		noexcept (noexcept(hash(*begin)))
	{
		uintmax_t result = 0;
		for (; begin != end; ++begin)
			result ^= hash(*begin);
		return result;
	}

	template <typename T>
	[[nodiscard]] constexpr auto hash_large(const T* value, const uintmax_t seed = 0) noexcept {
		static_assert(std::has_unique_object_representations_v<T>, "T must not have padding bytes");

		constexpr size_t size = sizeof(T);

		const auto bytes = std::bit_cast<std::array<std::byte, size>>(*value);
		const std::byte* cursor = bytes.data();
		const std::byte* const end = cursor + size;

		uintmax_t hash = seed;
		if constexpr (constexpr size_t chunkSize = sizeof(uintmax_t); Bitwise::is_multiple_of_power_of_2(size, chunkSize)) {
			for (; cursor != end; cursor += chunkSize) {
				std::array<std::byte, chunkSize> chunkBytes{};
				std::copy_n(cursor, chunkSize, chunkBytes.data());
				hash ^= std::bit_cast<uintmax_t>(chunkBytes);
			}
		}
		else {
			for (const std::byte* const lastFullChunk = end - (size % chunkSize); cursor != lastFullChunk; cursor += chunkSize) {
				std::array<std::byte, chunkSize> chunkBytes{};
				std::copy_n(cursor, chunkSize, chunkBytes.data());
				hash ^= std::bit_cast<uintmax_t>(chunkBytes);
			}

			std::array<std::byte, chunkSize> tailBytes{};
			std::copy_n(cursor, static_cast<size_t>(end - cursor), tailBytes.data());
			hash ^= std::bit_cast<uintmax_t>(tailBytes);
		}

		return hash;
	}

	template <typename T>
	[[nodiscard]] constexpr auto hash(const T& value) noexcept {
		if constexpr (constexpr size_t size = sizeof(value); size == 1)
			return std::bit_cast<uint8_t>(value);
		else if constexpr (size == 2)
			return std::bit_cast<uint16_t>(value);
		else if constexpr (size == 4)
			return std::bit_cast<uint32_t>(value);
		else if constexpr (size == 8)
			return std::bit_cast<uint64_t>(value);
		else
			return hash_large(reinterpret_cast_single_pointer(value));
	};

	template <typename T>
	[[nodiscard]] constexpr auto hash(const T& value, const uintmax_t seed) noexcept {
		if constexpr (constexpr size_t size = sizeof(value); size == 1)
			return seed ^ std::bit_cast<uint8_t>(value);
		else if constexpr (size == 2)
			return seed ^ std::bit_cast<uint16_t>(value);
		else if constexpr (size == 4)
			return seed ^ std::bit_cast<uint32_t>(value);
		else if constexpr (size == 8)
			return seed ^ std::bit_cast<uint64_t>(value);
		else
			return hash_large(reinterpret_cast_single_pointer(value), seed);
	};

}
