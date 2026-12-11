#pragma once

#include "General/Container.hpp"

#include <iostream>

#include "search.hpp"

namespace DSA {

	template <concepts::ContainerPolicy CONTAINER_POLICY>
	class String : public Collection<CONTAINER_POLICY, char> {
	public:

#pragma region Definitions

		using Base = CONTAINER_POLICY::template STRUCTURE<char>;
		using typename Base::INDEX;
		using typename Base::T;

#pragma endregion

	protected:

#pragma region Methods

		[[nodiscard]] constexpr static int compare_data(const char* left, const size_t leftLength, const char* right, const size_t rightLength) noexcept {
			if (const size_t commonSize = leftLength < rightLength ? leftLength : rightLength; commonSize != 0) {
				if (left == nullptr)
					return -1;
				if (right == nullptr)
					return 1;
				if (const int comparison = std::memcmp(left, right, commonSize); comparison != 0)
					return comparison;
			}
			return (leftLength > rightLength) - (leftLength < rightLength);
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		using Base::Base;

		/// @details If @p newData is not null-terminated, this could be very expensive.
		constexpr explicit String(const char* newData) noexcept : Base(std::strlen(newData)) {
			std::memcpy(Base::get_data(), newData, Base::get_capacity());
		}

		constexpr explicit String(const char* newData, const INDEX length) noexcept : Base(length) {
			std::memcpy(Base::get_data(), newData, length);
		}

#pragma endregion

#pragma region Methods

#pragma region Checks

		[[nodiscard]] constexpr bool contains(const T character) const noexcept {
			return Algorithms::has_character(Base::get_data(), Base::get_capacity(), character);
		}

		[[nodiscard]] constexpr bool contains_null_terminator() const noexcept {
			return Algorithms::has_zero(Base::get_data(), Base::get_capacity());
		}

#pragma endregion

#pragma region Getters

		[[nodiscard]] constexpr auto hash() const noexcept {
			constexpr auto chunkSize = sizeof(uintmax_t);
			uintmax_t result = 14695981039346656037ULL;
			const INDEX capacity = Base::get_capacity();
			const INDEX data = Base::get_data();
			for (uint32_t index = 0; index < capacity; index += chunkSize) {
				uintmax_t chunk;
				std::copy_n(data + index, chunkSize, &chunk);
				result = (result ^ chunk) * 1099511628211ULL;
			}
			return result;
		}

#pragma endregion

#pragma region Operators
		
		[[nodiscard]] constexpr char& operator[](const uint32_t index) noexcept {
			return Base::get(index);
		}
		
		[[nodiscard]] constexpr const char& operator[](const uint32_t index) const noexcept {
			return Base::get(index);
		}

#pragma region Comparison

		[[nodiscard]] constexpr bool operator!() const noexcept {
			return Base::get_data() != nullptr;
		}

#pragma region const char*

		[[nodiscard]] constexpr bool operator==(const char* other) const noexcept {
			const size_t otherSize = other == nullptr ? 0 : std::strlen(other);
			return compare_data(Base::get_data(), Base::get_capacity(), other, otherSize) == 0;
		}

		[[nodiscard]] constexpr bool operator!=(const char* other) const noexcept {
			return !(*this == other);
		}

		[[nodiscard]] constexpr bool operator>=(const char* other) const noexcept {
			const size_t otherSize = other == nullptr ? 0 : std::strlen(other);
			return compare_data(Base::get_data(), Base::get_capacity(), other, otherSize) >= 0;
		}

		[[nodiscard]] constexpr bool operator>(const char* other) const noexcept {
			const size_t otherSize = other == nullptr ? 0 : std::strlen(other);
			return compare_data(Base::get_data(), Base::get_capacity(), other, otherSize) > 0;
		}

		[[nodiscard]] constexpr bool operator<=(const char* other) const noexcept {
			const size_t otherSize = other == nullptr ? 0 : std::strlen(other);
			return compare_data(Base::get_data(), Base::get_capacity(), other, otherSize) <= 0;
		}

		[[nodiscard]] constexpr bool operator<(const char* other) const noexcept {
			const size_t otherSize = other == nullptr ? 0 : std::strlen(other);
			return compare_data(Base::get_data(), Base::get_capacity(), other, otherSize) < 0;
		}

#pragma endregion

#pragma region Self

		[[nodiscard]] constexpr bool operator==(const String& other) const noexcept {
			return compare_data(Base::get_data(), Base::get_capacity(), other.get_data(), other.get_capacity()) == 0;
		}

		[[nodiscard]] constexpr bool operator!=(const String& other) const noexcept {
			return !(*this == other);
		}

		[[nodiscard]] constexpr bool operator>=(const String& other) const noexcept {
			return compare_data(Base::get_data(), Base::get_capacity(), other.get_data(), other.get_capacity()) >= 0;
		}

		[[nodiscard]] constexpr bool operator>(const String& other) const noexcept {
			return compare_data(Base::get_data(), Base::get_capacity(), other.get_data(), other.get_capacity()) > 0;
		}

		[[nodiscard]] constexpr bool operator<=(const String& other) const noexcept {
			return compare_data(Base::get_data(), Base::get_capacity(), other.get_data(), other.get_capacity()) <= 0;
		}

		[[nodiscard]] constexpr bool operator<(const String& other) const noexcept {
			return compare_data(Base::get_data(), Base::get_capacity(), other.get_data(), other.get_capacity()) < 0;
		}

#pragma endregion

#pragma endregion

		friend std::ostream& operator<<(std::ostream& ostream, const String& t) {
			if (!t)
				ostream.write(t.get_data(), t.get_capacity());
			return ostream;
		}

#pragma endregion

#pragma endregion

	};

}
