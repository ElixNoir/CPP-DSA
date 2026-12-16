#pragma once

#include "General/Collection.hpp"
#include "search.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <iostream>

namespace DSA {

	/// @brief A capacity-bounded character sequence with hashing and comparison support.
	template <concepts::ContainerPolicy CONTAINER_POLICY>
	class String : public Collection<CONTAINER_POLICY, char> {
	public:

#pragma region Definitions

		using Base = Collection<CONTAINER_POLICY, char>;
		using typename Base::INDEX;
		using typename Base::T;

		constexpr static bool is_dynamic = Base::is_dynamic;

#pragma endregion

	protected:

#pragma region Methods

		[[nodiscard]] constexpr static int compare_data(const char* left, const size_t leftLength, const char* right, const size_t rightLength) noexcept {
			if (const size_t commonSize = leftLength < rightLength ? leftLength : rightLength; commonSize != 0) {
				if (left == nullptr)
					return -1;
				if (right == nullptr)
					return 1;
				for (size_t index = 0; index < commonSize; ++index) {
					const auto leftCharacter = static_cast<unsigned char>(left[index]);
					const auto rightCharacter = static_cast<unsigned char>(right[index]);
					if (leftCharacter != rightCharacter)
						return static_cast<int>(leftCharacter) - static_cast<int>(rightCharacter);
				}
			}
			return (leftLength > rightLength) - (leftLength < rightLength);
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		using Base::Base;

		/// @details If @p newData is not null-terminated, this could be very expensive.
		constexpr explicit String(const char* newData)
			noexcept (noexcept(Base(std::strlen(newData)))) : Base(std::strlen(newData)) {
			std::copy_n(newData, Base::get_capacity(), Base::get_data());
		}

		constexpr explicit String(const char* newData, const INDEX length)
			noexcept (noexcept(Base(length))) : Base(length) {
			std::copy_n(newData, length, Base::get_data());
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
			const char* const data = Base::get_data();
			for (uint32_t index = 0; index < capacity; index += chunkSize) {
				std::array<char, chunkSize> bytes{};
				std::copy_n(data + index, std::min<size_t>(chunkSize, capacity - index), bytes.begin());
				const auto chunk = std::bit_cast<uintmax_t>(bytes);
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
			return Base::has_data();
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

#pragma region Testing

		[[nodiscard]] static bool run_tests()
			requires is_dynamic
		{
			String first("alpha");
			String equal("alpha");
			String greater("beta");
			const String withNull("a\0b", 3);
			const bool comparisonsMatch = first == equal && first < greater && first == "alpha";
			const bool containsMatch = first.contains('p') && !first.contains_null_terminator()
				&& withNull.contains_null_terminator();
			if (const bool hashesMatch = first.hash() == equal.hash();
				!comparisonsMatch || !containsMatch || !hashesMatch)
				return false;

			first[0] = 'b';
			return first == "blpha" && first > equal;
		}

#pragma endregion

#pragma endregion

	};

}
