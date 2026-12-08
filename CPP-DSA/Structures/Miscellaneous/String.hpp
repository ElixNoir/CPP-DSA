#pragma once

#include "../../Algorithms/Memory/hash.hpp"

#include <cstdint>
#include <cstring>
#include <iostream>

namespace DSA {

	class String {
	protected:

		char* data = nullptr;
		uint32_t size = 0;

		[[nodiscard]] constexpr static int compare_data(const char* left, const size_t leftSize, const char* right, const size_t rightSize) noexcept {
			const size_t commonSize = leftSize < rightSize ? leftSize : rightSize;
			if (commonSize != 0) {
				if (left == nullptr)
					return -1;
				if (right == nullptr)
					return 1;
				if (const int comparison = std::memcmp(left, right, commonSize); comparison != 0)
					return comparison;
			}
			return (leftSize > rightSize) - (leftSize < rightSize);
		}

	public:
		using INDEX = uint32_t;

#pragma region Constructors & Destructors

		constexpr String(char* data) noexcept : data(data), size(data == nullptr ? 0 : static_cast<uint32_t>(std::strlen(data))) {}

		constexpr String(char* data, const uint32_t size) noexcept : data(data), size(size) {}

#pragma endregion

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr const char* get_data() const noexcept {
			return data;
		}

		[[nodiscard]] constexpr uint32_t get_size() const noexcept {
			return size;
		}

		[[nodiscard]] constexpr auto hash() const noexcept {
			uintmax_t result = 14695981039346656037ULL;
			for (uint32_t index = 0; index < size; ++index) {
				result ^= static_cast<uint8_t>(data[index]);
				result *= 1099511628211ULL;
			}
			return result;
		}

#pragma endregion

#pragma region Operators

		[[nodiscard]] constexpr char operator[](uint32_t index) const noexcept {
			return data[index];
		}

		[[nodiscard]] constexpr char& operator[](uint32_t index) noexcept {
			return data[index];
		}

#pragma region Comparison

		[[nodiscard]] constexpr bool operator!() const noexcept {
			return !data;
		}

#pragma region const char*

		[[nodiscard]] constexpr bool operator==(const char* other) const noexcept {
			const size_t otherSize = other == nullptr ? 0 : std::strlen(other);
			return compare_data(data, size, other, otherSize) == 0;
		}

		[[nodiscard]] constexpr bool operator!=(const char* other) const noexcept {
			return !(*this == other);
		}

		[[nodiscard]] constexpr bool operator>=(const char* other) const noexcept {
			const size_t otherSize = other == nullptr ? 0 : std::strlen(other);
			return compare_data(data, size, other, otherSize) >= 0;
		}

		[[nodiscard]] constexpr bool operator>(const char* other) const noexcept {
			const size_t otherSize = other == nullptr ? 0 : std::strlen(other);
			return compare_data(data, size, other, otherSize) > 0;
		}

		[[nodiscard]] constexpr bool operator<=(const char* other) const noexcept {
			const size_t otherSize = other == nullptr ? 0 : std::strlen(other);
			return compare_data(data, size, other, otherSize) <= 0;
		}

		[[nodiscard]] constexpr bool operator<(const char* other) const noexcept {
			const size_t otherSize = other == nullptr ? 0 : std::strlen(other);
			return compare_data(data, size, other, otherSize) < 0;
		}

#pragma endregion

#pragma region Self

		[[nodiscard]] constexpr bool operator==(const String& other) const noexcept {
			return compare_data(data, size, other.data, other.size) == 0;
		}

		[[nodiscard]] constexpr bool operator!=(const String& other) const noexcept {
			return !(*this == other);
		}

		[[nodiscard]] constexpr bool operator>=(const String& other) const noexcept {
			return compare_data(data, size, other.data, other.size) >= 0;
		}

		[[nodiscard]] constexpr bool operator>(const String& other) const noexcept {
			return compare_data(data, size, other.data, other.size) > 0;
		}

		[[nodiscard]] constexpr bool operator<=(const String& other) const noexcept {
			return compare_data(data, size, other.data, other.size) <= 0;
		}

		[[nodiscard]] constexpr bool operator<(const String& other) const noexcept {
			return compare_data(data, size, other.data, other.size) < 0;
		}

#pragma endregion

#pragma endregion

		friend std::ostream& operator<<(std::ostream& ostream, const String& t) {
			if (t.data != nullptr)
				ostream.write(t.data, t.size);
			return ostream;
		}

#pragma endregion

#pragma endregion

	};

}