#pragma once

#include "Math.hpp"
#include "../Memory/swap.hpp"

#include <bit>
#include <cmath>
#include <limits>

namespace Algorithms::NumberTheory {

#pragma region Numeric Properties

	template <typename T>
	requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_abundant(T value) noexcept {
		uint64_t n = 0;
		return (!Math::to_non_negative_uint(value, n) || n < 12) ? false : Math::sum_proper_divisors(n) > n;
	}

	template <typename T, typename U>
	requires std::is_fundamental_v<T> && std::is_fundamental_v<U>
	[[nodiscard]] constexpr bool is_coprime(T a, U b) noexcept {
		uint64_t x = 0, y = 0;
		if (!Math::to_non_negative_uint(a, x) || !Math::to_non_negative_uint(b, y))
			return false;

		while (y != 0) {
			const uint64_t rem = x % y;
			x = y;
			y = rem;
		}

		return x == 1;
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_deficient(T value) noexcept {
		uint64_t n = 0;
		return (!Math::to_non_negative_uint(value, n) || n == 0) ? false : Math::sum_proper_divisors(n) < n;
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_even(T value) noexcept {
		if constexpr (std::is_floating_point_v<T>)
			return std::isfinite(value) && std::fmod(value, T{2}) == 0;
		else
			return (value & 1) == 0;
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_factorial(T value) noexcept {
		for (auto i : Constants::Factorials)
			if (value == i)
				return true;

		return false;
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_fibonacci(T value) noexcept {
		uint64_t n = 0;
		if (!Math::to_non_negative_uint(value, n))
			return false;

		// Iterative generation avoids 5*n^2 overflow and executes at most 93 iterations for uint64_t
		uint64_t a = 0, b = 1;
		while (a < n) {
			if (b > std::numeric_limits<uint64_t>::max() - a) {
				a = b;
				break;
			}
			const uint64_t next = a + b;
			a = b;
			b = next;
		}

		return a == n;
	}

	template <std::integral T, bool SAFE = false>
	[[nodiscard]] constexpr bool is_multiple_of(T value, T base)
		noexcept (SAFE)
	{
		if constexpr (SAFE)
			if (base == 0)
				return false;
		return value % base == 0;
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_natural(T value) noexcept {
		if constexpr (std::is_floating_point_v<T>)
			return std::isfinite(value) && value >= 1 && std::trunc(value) == value;
		else
			return value >= 1;
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_odd(T value) noexcept {
		if constexpr (std::is_floating_point_v<T>)
			return std::isfinite(value) && std::trunc(value) == value && std::fmod(value, T{2}) != 0;
		else
			return !is_even(value);
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_palindromic(T value) noexcept {
		uint64_t n = 0;
		if (!Math::to_non_negative_uint(value, n))
			return false;
		if (n < 10)
			return true;
		if (n % 10 == 0)
			return false;

		uint64_t reversed_half = 0;
		while (n > reversed_half) {
			reversed_half = reversed_half * 10 + (n % 10);
			n /= 10;
		}

		return (n == reversed_half) || (n == reversed_half / 10);
	}


	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_perfect(T value) noexcept {
		uint64_t n = 0;
		return (!Math::to_non_negative_uint(value, n) || n < 6) ? false : Math::sum_proper_divisors(n) == n;
	}

	template <std::integral T>
	[[nodiscard]] constexpr bool is_prime(T value) noexcept { //. sieve next?
		uint64_t n = 0;
		if (!Math::to_non_negative_uint(value, n) || n <= 1)
			return false;
		if (n <= 3)
			return true;
		if (n % 2 == 0 || n % 3 == 0)
			return false;

		for (uint64_t i = 5; i <= n / i; i += 6)
			if (n % i == 0 || n % (i + 2) == 0)
				return false;

		return true;
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_rational(T value) noexcept {
		if constexpr (std::is_floating_point_v<T>)
			return std::isfinite(value) && std::trunc(value) != value;
		else
			return false;
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_signed(T value) noexcept {
		if constexpr (std::is_unsigned_v<T>)
			return false;
		else
			return value < 0;
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_unsigned(T value) noexcept {
		if constexpr (std::is_signed_v<T>)
			return value >= 0;
		else
			return true;
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr bool is_whole(T value) noexcept {
		if constexpr (std::is_floating_point_v<T>)
			return std::isfinite(value) && value >= 0 && std::trunc(value) == value;
		else if constexpr (std::is_signed_v<T>)
			return value >= 0;
		else
			return true;
	}

	template <typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr auto magnitude_of(T value) noexcept {
		return Math::absolute_value(value);
	}

#pragma endregion

#pragma region Greatest Common Divisor

	template <std::integral T, auto gcd_callback>
	constexpr T gcd(T dividend, T divisor) noexcept {
		return gcd_callback(dividend, divisor);
	}

	template <std::integral T, auto gcd_callback>
	constexpr T gcd(T* arguments, const size_t length) noexcept {
		T gcd = arguments[0];
		for (size_t index = 1; index < length; ++index)
			gcd = gcd_callback(gcd, arguments[index]);

		return gcd;
	}

	template <std::integral T>
	constexpr T gcd_binary(T dividend, T divisor) noexcept {
		if (dividend == 0)
			return divisor;
		if (divisor == 0)
			return dividend;

		int shift = std::countr_zero(dividend | divisor);
		dividend >>= std::countr_zero(dividend);
		do {
			divisor >>= std::countr_zero(divisor);
			swap_if(dividend, divisor, dividend > divisor);
			divisor -= dividend;
		} while (divisor != 0);

		return dividend << shift;
	}

	template <std::integral T>
	constexpr T gcd_euclidean(T dividend, T divisor) noexcept {
		while (divisor != 0) {
			const T remainder = dividend % divisor;
			dividend = divisor;
			divisor = remainder;
		}

		return dividend;
	}

#pragma endregion

	constexpr double harmonic_sum(const size_t n) noexcept {
		const size_t square = n * n;
		const size_t square2 = square * square;
		return Math::natural_logarithm(n)
		       + 1.0 / static_cast<double>(n << 1)
		       - 1.0 / static_cast<double>(square * 12)
		       + 1.0 / static_cast<double>(square2 * 120)
		       - 1.0 / static_cast<double>(square * square2 * 252)
		       + Constants::euler_mascheroni_constant;
	}

#pragma region Least Common Multiple

	template <std::integral T, auto gcd_callback>
	constexpr T lcm(const T dividend, const T divisor) noexcept {
		return dividend * divisor / gcd_callback(dividend, divisor);
	}

	template <std::integral T, auto gcd_callback>
	constexpr T lcm(T* const arguments, const size_t length) noexcept {
		T lcm = arguments[0];
		for (size_t index = 1; index < length; ++index) {
			T value = arguments[index];
			lcm = (lcm / gcd_callback(lcm, value)) * value;
		}

		return lcm;
	}

#pragma endregion

	template <std::unsigned_integral T, std::unsigned_integral U>
	constexpr void load_euler_totient(T* const golden_ratio, const U* primes, const uint64_t* sieve, const U end, const U start = 3) noexcept {
		for (U integer = start | 1; integer <= end; integer += 2) {
			if (!((sieve[integer >> 6] >> (integer & 0x3F)) & 1ULL))
				continue;
			for (U index = integer; index <= end; index += integer << 1)
				golden_ratio[index] -= golden_ratio[index] / integer;
		}
	}

	template<std::unsigned_integral T>
	constexpr size_t load_primes(T* const primes, const uint64_t* sieve, const T end, const T start = 3) noexcept {
		size_t top = 0;
		for (T integer = start | 1; integer <= end; integer += 2)
			if ((sieve[integer >> 6] >> (integer & 0x3F)) & 1ULL)
				primes[top++] = integer;
		return top;
	}

	constexpr void load_primes_sieve(uint64_t* const sieve, const size_t end, const size_t start = 3) noexcept {
		sieve[0] |= 4;
		for (size_t integer = start | 1; integer * integer <= end; integer += 2) {
			if (!((sieve[integer >> 6] >> (integer & 0x3F)) & 1ULL))
				continue;
			for (size_t index = integer * integer; index <= end; index += integer << 1)
				sieve[index >> 6] &= ~(1ULL << (index & 0x3F));
		}
	}

}
