#pragma once

#include "Math.hpp"
#include "../../Structures/General/Comparable.hpp"
#include "../Memory/Memory.hpp"

#include <limits>
#include <numeric>

namespace Algorithms::Combinatorics {

	constexpr double fibonacci(const uint32_t nth) noexcept {
		return Math::power(Constants::golden_ratio, nth) / Constants::square_root_of_5 + .5;
	}

	template <typename T>
	constexpr double ln_abs_gamma(const T data) noexcept {
		if constexpr (std::same_as<T, double>)
			return lgamma(data);
		else if constexpr (std::same_as<T, float>)
			return lgammaf(data);
		else
			return lgammal(data);
	}

	template <typename T>
	constexpr double true_gamma(const T data) noexcept {
		if constexpr (std::same_as<T, double>)
			return tgamma(data);
		else if constexpr (std::same_as<T, float>)
			return tgammaf(data);
		else
			return tgammal(data);
	}

	constexpr double upper_incomplete_gamma_integer(const uint32_t alpha, const double rate) noexcept {
		if (alpha == 0 || rate < 0)
			return 0.0;
		if (rate == 0)
			return Math::exponential(ln_abs_gamma(alpha));

		double sum = 0;
		for (uint32_t k = 0; k < alpha; ++k)
			sum += Math::exponential(k * Math::natural_logarithm(rate) - ln_abs_gamma(k + 1));

		return Math::exponential(ln_abs_gamma(alpha) - rate) * sum;
	}

	constexpr uint64_t choose(const uint32_t n, uint32_t r) noexcept { //. pascal table next?
		if (r > n)
			return 0;
		if (r == 0 || r == n)
			return 1;
		if (r > (n >> 1))
			r = n - r;

		uint64_t result = 1;
		for (uint32_t i = 1; i <= r; ++i) {
			uint64_t numerator = n - r + i;
			uint64_t denominator = i;
			const uint64_t numeratorGcd = std::gcd(numerator, denominator);
			numerator /= numeratorGcd;
			denominator /= numeratorGcd;
			const uint64_t resultGcd = std::gcd(result, denominator);
			result /= resultGcd;
			denominator /= resultGcd;
			if (denominator != 1)
				return std::numeric_limits<uint64_t>::max();
			if (result > std::numeric_limits<uint64_t>::max() / numerator)
				return std::numeric_limits<uint64_t>::max();
			result *= numerator;
		}

		return result;
	}

	template <DSA::concepts::Comparable T>
	constexpr uint64_t permutation_identity_of(const T* const initial, const uint8_t length, const T* const target)
		noexcept(std::is_nothrow_copy_constructible_v<T>)
	{
		if (length > 18)
			return std::numeric_limits<uint64_t>::max();

		T available[18];
		Memory::copy_construct_range(available, available + length, initial);
		uint8_t top = length;
		uint64_t identity = 0;

		for (uint8_t index = 0; index < length; ++index) {
			const auto& data = target[index];
			uint8_t position = 0;
			while (position < top && data != available[position])
				++position;
			if (position == top) {
				Memory::destroy_range(available, available + length);
				return std::numeric_limits<uint64_t>::max();
			}
			identity += position * Constants::Factorials[length - index - 1];
			while (++position < top)
				available[position - 1] = available[position];
			--top;
		}

		Memory::destroy_range(available, available + length);

		return identity;
	}

	template <DSA::concepts::Comparable T>
	constexpr void permute(T* const data, const uint8_t length, uint64_t identity)
		noexcept(std::is_nothrow_copy_constructible_v<T>)
	{
		if (length > 18 || identity >= Constants::Factorials[length])
			return;

		T available[18];
		Memory::copy_construct_range(available, available + length, data);

		for (uint8_t index = 0; index < length; ++index) {
			const uint64_t factorial = Constants::Factorials[length - index - 1];
			const auto position = static_cast<uint8_t>(identity / factorial);
			if (position >= length - index) {
				Memory::destroy_range(available, available + length);
				return;
			}

			data[index] = available[position];
			identity %= factorial;
			for (uint8_t availableIndex = position + 1; availableIndex < length - index; ++availableIndex)
				available[availableIndex - 1] = available[availableIndex];
		}

		Memory::destroy_range(available, available + length);
	}

}
