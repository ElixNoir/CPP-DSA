#pragma once

#include "Aggregation.hpp"
#include "Combinatorics.hpp"
#include "../../Structures/General/Iterator.hpp"
#include "MathConstants.hpp"
#include "../Search/Selection.hpp"
#include "../../Structures/Generators/Random/Xoshiro256.hpp"

namespace Algorithms::Statistics {

#pragma region General

	template <typename T>
	constexpr auto deviation(const T value, const T expectedValue) noexcept {
		return value - expectedValue;
	}

	template <typename T, DSA::concepts::InputIterator<T> ITERATOR>
	constexpr T mean_of(ITERATOR begin, const size_t count) noexcept {
		return Aggregation::sum(begin, count) / count;
	}

	template <typename T, DSA::concepts::InputIterator<T> ITERATOR>
	constexpr T mean_of(ITERATOR begin, ITERATOR end) noexcept {
		T count = 0;
		T sum = 0;
		while (begin != end) {
			sum += *(begin++);
			++count;
		}
		return sum / count;
	}

	template <DSA::concepts::Comparable T>
		requires std::is_swappable_v<T>
	constexpr T median_of(T* value, const size_t count)
		noexcept (std::is_nothrow_swappable_v<T>)
	{
		DSA::Xoshiro256 randomNumberGenerator{0x6A09E667F3BCC909ULL};
		return Selection::quick_select(value, 0, count - 1, count >> 1, randomNumberGenerator);
	}

	template <typename T, DSA::concepts::InputIterator<T> ITERATOR>
	constexpr auto interquartile_range_from_sorted(ITERATOR begin, const size_t count) noexcept {
		if constexpr (DSA::is_contiguous_iterator_v<ITERATOR>)
			return median_of(begin + (count >> 1), count >> 1) - median_of(begin, count >> 1);
	}

	constexpr double z_score(const double deviation, const double standardDeviation) noexcept {
		return deviation / standardDeviation;
	}

	constexpr double standardize(const double deviation, const double standardDeviation) noexcept {
		return z_score(deviation * Constants::square_root_of_2, standardDeviation);
	}

	constexpr double standard_deviation(const double variance) noexcept {
		return Math::square_root(variance);
	}

	constexpr double standard_error(const double standardDeviation, const size_t count) noexcept {
		return standardDeviation / Math::square_root(count);
	}

	constexpr double standard_error_of_proportion(const double proportion, const size_t count) noexcept {
		return Math::square_root(proportion * (1 - proportion) / static_cast<double>(count));
	}

	template <typename T, DSA::concepts::InputIterator<T> ITERATOR>
	constexpr T variance_of(ITERATOR begin, ITERATOR end, const size_t count) noexcept {
		T mean = mean_of(begin, end, count);
		T squareDifference = 0;
		while (begin != end)
			squareDifference += Math::square(*(begin++) - mean);
		return squareDifference / count;
	}

	template <typename T, DSA::concepts::InputIterator<T> ITERATOR>
	constexpr T welford_variance_of(ITERATOR begin, ITERATOR end) noexcept {
		T mean = 0;
		T mean2 = 0;
		T count = 0;

		while (begin != end) {
			++count;
			const T value = *(begin++);
			const T delta = value - mean;
			mean += delta / count;
			mean2 += delta * (value - mean);
		}

		return mean2 / count;
	}

#pragma endregion

#pragma region Distribution

#pragma region Bernoulli Distribution

	constexpr double bernoulli_expected_value(const double probability) noexcept {
		return probability;
	}

	constexpr double bernoulli_pmf(const double probability, const double value) noexcept {
		return Math::power(probability, value)
		       * Math::power(1 - probability, 1 - value);
	}

	constexpr double bernoulli_variance(const double probability) noexcept {
		return probability * (1 - probability);
	}

	constexpr double bernoulli_standard_deviation(const double probability) noexcept {
		return Math::square_root(bernoulli_variance(probability));
	}

#pragma endregion

#pragma region Binomial Distribution

	constexpr double binomial_cdf(const uint64_t count, const double probability, const double k) noexcept {
		double sum = 0.0;
		for (int i = 0; i < k; ++i)
			sum += static_cast<double>(Combinatorics::choose(count, i)) * Math::power(probability, i) * Math::power(1 - probability, count - i);
		return sum;
	}

	constexpr double binomial_expected_value(const uint64_t count, const double probability) noexcept {
		return static_cast<double>(count) * probability;
	}

	constexpr double binomial_pmf(const uint64_t count, const double probability, const double k) noexcept {
		return static_cast<double>(
			       Combinatorics::choose(count, static_cast<uint32_t>(k)))
		       * Math::power(probability, k)
		       * Math::power(1 - probability, static_cast<double>(count) - k);
	}

	constexpr double binomial_variance(const uint64_t count, const double probability) noexcept {
		return static_cast<double>(count) * probability * (1 - probability);
	}

	constexpr double binomial_standard_deviation(const uint64_t count, const double probability) noexcept {
		return Math::square_root(binomial_variance(count, probability));
	}

#pragma endregion

#pragma region Exponential Distribution

#pragma region CDF

	constexpr double exponential_greater_cdf(const double rate, const double value) noexcept {
		return Math::exponential(-value * rate);
	}

	constexpr double exponential_less_cdf(const double rate, const double value) noexcept {
		return 1.0 - exponential_greater_cdf(rate, value);
	}

#pragma endregion

	constexpr double exponential_expected_value(const double rate) noexcept {
		return 1.0 / rate;
	}

	constexpr double exponential_pdf(const double rate, const double value) noexcept {
		return rate * Math::exponential(-value * rate);
	}

	constexpr double exponential_variance(const double rate) noexcept {
		return 1.0 / (rate * rate);
	}

#pragma endregion

#pragma region Gamma Distribution

#pragma region CDF

	constexpr double gamma_greater_cdf(const uint64_t shape, const double rate, const double value) noexcept {
		if (shape == 0 || rate < 0 || value < 0)
			return 0;
		const double x = value * rate;
		double sum = 0;
		double term = 1;
		for (uint64_t k = 0; k < shape; ++k) {
			sum += term;
			term *= x / static_cast<double>(k + 1);
		}
		return sum * Math::exponential(-x);
	}

	constexpr double gamma_shape_of_2_greater_cdf(const double rate, const double value) noexcept {
		const double x = value * rate;
		return Math::exponential(-x) * (x + 1.0);
	}

	constexpr double gamma_less_cdf(const uint64_t shape, const double rate, const double value) noexcept {
		return 1.0 - gamma_greater_cdf(shape, rate, value);
	}

	constexpr double gamma_shape_of_2_less_cdf(const double rate, const double value) noexcept {
		return 1.0 - gamma_shape_of_2_greater_cdf(rate, value);
	}

#pragma endregion

	constexpr double gamma_expected_value(const double shape, const double rate) noexcept {
		return shape / rate;
	}

	constexpr double gamma_pdf(const double shape, const double rate, const double value) noexcept {
		if (shape <= 0 || rate < 0 || value < 0)
			return 0;
		return Math::power(rate, shape)
		       * Math::power(value, shape - 1)
		       * Math::exponential(-value * rate)
		       * Math::exponential(-Combinatorics::ln_abs_gamma(shape));
	}

	constexpr double gamma_variance(const double shape, const double rate) noexcept {
		return shape / (rate * rate);
	}

#pragma endregion

#pragma region Geometric Distribution

#pragma region CDF

	constexpr double geometric_less_cdf(double probability, double k) noexcept {
		return Math::power(1 - probability, k);
	}

	constexpr double geometric_greater_cdf(double probability, double k) noexcept {
		return 1 - geometric_less_cdf(probability, k);
	}

#pragma endregion

	constexpr double geometric_expected_value(const double probability) noexcept {
		return 1.0 / probability;
	}

	constexpr double geometric_pdf(const double probability, const double k) noexcept {
		return probability * Math::power(1.0 - probability, k - 1.0);
	}

	constexpr double geometric_variance(const double probability) noexcept {
		return (1.0 - probability) / (probability * probability);
	}

#pragma endregion

#pragma region Normal Distribution

#pragma region CDF

	constexpr double normal_less_cdf(double deviation, double standardDeviation) noexcept {
		return erfc(-deviation / (standardDeviation * Constants::square_root_of_2)) / 2;
	}

	constexpr double normal_greater_cdf(double deviation, double standardDeviation) noexcept {
		return 1 - normal_less_cdf(deviation, standardDeviation);
	}

#pragma endregion

	constexpr double normal_expected_value(const double deviation, const double variance) noexcept {
		return -Math::square(deviation) / (variance * 2.0);
	}

	constexpr double normal_pdf(const double deviation, const double variance) noexcept {
		return Math::exponential(normal_expected_value(deviation, variance))
		       / standard_deviation(variance * Constants::pies);
	}

	constexpr double normal_variance(const double variance) noexcept {
		return variance;
	}

#pragma endregion

#pragma region Poisson Distribution

	// memoryless

#pragma region CDF

	constexpr double poisson_greater_cdf(const double rate, const uint64_t k) noexcept {
		double sum = 0;
		for (int i = 0; i < k; ++i)
			sum += Math::power(rate, i) * Math::exponential(-rate) / static_cast<double>(Constants::Factorials[i]);
		return sum;
	}

	constexpr double poisson_less_cdf(const double rate, const uint64_t k) noexcept {
		return 1.0 - poisson_greater_cdf(rate, k);
	}

#pragma endregion

	constexpr double poisson_cf(const double rate) noexcept {
		return 0.0; //. TO-DO
	}

	constexpr double poisson_entropy(const double rate) noexcept {
		return 0.0; //. TO-DO
	}

	constexpr double poisson_excess_kurtosis(const double rate) noexcept {
		return 1.0 / rate;
	}

	constexpr double poisson_expected_value(const double rate, const double time) noexcept {
		return rate * time;
	}

	constexpr double poisson_fisher_information(const double rate) noexcept {
		return 1.0 / rate;
	}

	constexpr double poisson_mgf(const double rate) noexcept {
		return 0.0; //. TO-DO
	}

	constexpr double poisson_mean(const double rate) noexcept {
		return rate;
	}

	constexpr double poisson_median_approximate(const double rate) noexcept {
		return rate + 1.0 / 3.0 - 1.0 / (rate * 50.0);
	}

	constexpr double poisson_mode(double rate) noexcept {
		return 0.0; //. TO-DO
	}

	// -inf < x < inf
	constexpr double poisson_pdf(const double rate, const uint64_t k) noexcept {
		return Math::power(rate, k) * Math::exponential(-rate) / static_cast<double>(Constants::Factorials[k]);
	}

	constexpr double poisson_pgf(const double rate) noexcept {
		return 0.0; //. TO-DO
	}

	constexpr double poisson_skewness(const double rate) noexcept {
		return 1.0 / Math::square_root(rate);
	}

	constexpr double poisson_variance(const double rate) noexcept {
		return rate;
	}

#pragma endregion

#pragma region Uniform Distribution

#pragma region CDF

	constexpr double uniform_cdf(const double minimumX, const double maximumX, const double value) noexcept {
		return (value - minimumX) / (maximumX - minimumX);
	}

	constexpr double uniform_cdf_piecewise(const double minimumX, const double maximumX, const double value) noexcept {
		if (value < minimumX)
			return 0;
		if (value > maximumX)
			return 1.0;
		return uniform_cdf(minimumX, maximumX, value);
	}

	constexpr double uniform_cdf_deviation(const double deviation, const double sigma) noexcept {
		return (deviation / (sigma * Constants::square_root_of_3) + 1.0) / 2.0;
	}

	constexpr double uniform_cdf_deviation_piecewise(const double deviation, const double sigma) noexcept {
		const double r = sigma * Constants::square_root_of_3;
		if (Math::absolute_value(deviation) > r)
			return deviation > 0;
		return (deviation / r + 1) / 2;
	}

#pragma endregion

	constexpr double uniform_expected_value(const double minimumX, const double maximumX) noexcept {
		return (maximumX + minimumX) / 2.0;
	}

	constexpr double uniform_pdf(const double minimumX, const double maximumX) noexcept {
		return 1.0 / (maximumX - minimumX);
	}

	constexpr double uniform_variance(const double minimumX, const double maximumX) noexcept {
		return Math::square(maximumX - minimumX) / 12.0;
	}

#pragma endregion

#pragma endregion

	constexpr bool is_markov_chain() noexcept {
		return false; //. TODO
	}

	constexpr double probability_of_switch_to_a(const double probabilityOfA, const double probASwitch, const double probBSwitch) noexcept {
		return probabilityOfA * (1.0 - probASwitch) + (1.0 - probabilityOfA) * probBSwitch;
	}

}
