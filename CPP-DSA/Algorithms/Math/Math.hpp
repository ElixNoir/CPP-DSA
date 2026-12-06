#pragma once

#include "MathConstants.hpp"
#include "../../Structures/General/Multipliable.hpp"
#include "../../Utilities/Traits.hpp"

#include <cmath>
#include <concepts>
#include <limits>

namespace Algorithms::Math {

	using std::int64_t;
	using std::uint32_t;
	using std::uint64_t;

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto absolute_value(T value) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::abs(x); }; !is_const_invocable<decltype(t), T>)
				return std::abs(value);
			else
				return value < 0 ? -value : value;
		}
		return std::abs(value);
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto ceiling(T value) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::ceil(x); }; !is_const_invocable<decltype(t), T>)
				return std::ceil(value);
			else if constexpr (std::is_integral_v<T>)
				return value;
			else {
				const int64_t v = value;
				return value > T(v) ? T(v + 1) : T(v);
			}
		}
		return std::ceil(value);
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto floor(T value) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::floor(x); }; !is_const_invocable<decltype(t), T>)
				return std::floor(value);
			else if constexpr (std::is_integral_v<T>)
				return value;
			else {
				const int64_t v = value;
				return value < T(v) ? T(v - 1) : T(v);
			}
		}
		return std::floor(value);
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto round(T value) noexcept {
		if consteval {
			constexpr auto t = [](auto x) { return std::round(x); };
			if constexpr (!is_const_invocable<decltype(t), T>)
				return std::round(value);
			else if constexpr (std::is_integral_v<T>)
				return value;
			else {
				const int64_t v = value;
				return (value - T(v)) < 0.5 ? T(v) : T(v + 1);
			}
		}
		return std::round(value);
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto is_finite(T value) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::isfinite(x); }; !is_const_invocable<decltype(t), T>)
				return std::isfinite(value);
			else {
				if constexpr (std::is_floating_point_v<T>)
					return (value - value) == T(0);
				else
					return true;
			}
		}
		return std::isfinite(value);
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto is_nan(T value) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::isnan(x); }; !is_const_invocable<decltype(t), T>)
				return std::isnan(value);
			else {
				if constexpr (std::is_floating_point_v<T>)
					return value != value;
				else
					return false;
			}
		}
		return std::isnan(value);
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto sign_number(T value) noexcept {
		return (T(0) < value) - (value < T(0));
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto truncate(T value) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::trunc(x); }; !is_const_invocable<decltype(t), T>)
				return std::trunc(value);
			else {
				constexpr T max_exact_int = static_cast<T>(1ULL << std::numeric_limits<T>::digits);
				if constexpr (std::is_floating_point_v<T>)
					return value >= max_exact_int | value <= -max_exact_int || value != value;
				else
					return true;
			}
		}
		return std::trunc(value);
	}

	// Normalize any fundamental type into an unsigned 64-bit integer if it represents a non-negative integer
	template <typename T>
	constexpr bool to_non_negative_uint(T value, uint64_t& out) noexcept {
		if constexpr (std::is_same_v<std::remove_cv_t<T>, bool> || std::is_void_v<T> || std::is_null_pointer_v<T>) {
			return false;
		} else if constexpr (std::is_floating_point_v<T>) {
			if (value < T{0} || value != value)
				return false; // negative or NaN

			const auto truncated = static_cast<uint64_t>(value);

			if (static_cast<T>(truncated) != value)
				return false; // has fractional part or overflows uint64_t

			out = truncated;

			return true;
		} else {
			if constexpr (std::is_signed_v<T>)
				if (value < 0)
					return false;

			out = static_cast<uint64_t>(value);

			return true;
		}
	}

#pragma region e

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto exponential(T exponent) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::exp(x); }; !is_const_invocable<decltype(t), T>)
				return std::exp(exponent);
			else {
				double sum = 1.0;
				double term = 1.0;
				for (int i = 1; i < 30; ++i) {
					term *= exponent / i;
					sum += term;
				}

				return sum;
			}
		}
		return std::exp(exponent);
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto natural_logarithm(T value) {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::log(x); }; !is_const_invocable<decltype(t), T>)
				return std::log(value);
			else {
				if (value < 0.0 || value != value)
					return std::numeric_limits<double>::quiet_NaN();
				if (value == 0.0)
					return -std::numeric_limits<double>::infinity();
				if (value == std::numeric_limits<double>::infinity())
					return value;
				if (value == 1.0)
					return 0.0;

				int k = 0;
				double m = value;

				while (m > Constants::square_root_of_2) {
					if (m > 1073741824.0) {
						m *= 9.31322574615478515625e-10;
						k += 30;
					} else {
						m /= 2;
						++k;
					}
				}
				while (m < Constants::inverse_square_root_of_2) {
					if (m < 9.31322574615478515625e-10) {
						m *= 1073741824.0;
						k -= 30;
					} else {
						m *= 2.0;
						--k;
					}
				}

				const double y = (m - 1.0) / (m + 1.0);
				const double y2 = y * y;

				double term = y;
				double sum = y;

				for (int i = 3; i <= 25; i += 2) {
					term *= y2;
					const double next_sum = sum + (term / static_cast<double>(i));
					if (next_sum == sum)
						break;
					sum = next_sum;
				}

				return sum * 2.0 + static_cast<double>(k) * Constants::natural_logarithm_of_2;
			}
		}
		return std::log(value);
	}

#pragma endregion

#pragma region Powers

	[[nodiscard]] consteval static int64_t integer_power(const int64_t base, const int exponent, const int64_t result = 1) noexcept {
		return exponent < 1 ? result : integer_power(base * base, exponent >> 1, (exponent & 1) ? result * base : result);
	}

	template<typename T, typename U>
		requires (std::is_fundamental_v<T> && std::is_fundamental_v<U>)
	[[nodiscard]] constexpr static auto power(T base, U exponent) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x, auto y) { return std::pow(x, y); }; !is_const_invocable<decltype(t), T>)
				return std::pow(base, exponent);
			else {
				if constexpr (std::unsigned_integral<T> && std::unsigned_integral<U>)
					return ipower(base, exponent);
				else {
					if (exponent == 0)
						return 1.0;

					double result = 1.0;
					double p = (exponent > 0) ? base : 1.0 / base;
					uint32_t abs_exp = exponent > 0 ? exponent : -exponent;
					while (abs_exp > 0) {
						if (abs_exp & 1)
							result *= p;
						p *= p;
						abs_exp /= 2;
					}

					return result;
				}
			}
		}
		return std::pow(base, exponent);
	}

	template<typename T>
		requires DSA::concepts::Multipliable<T>
	[[nodiscard]] constexpr static T cube(T value) noexcept {
		return value * value * value;
	}

	template<typename T>
		requires DSA::concepts::Multipliable<T>
	[[nodiscard]] constexpr static T square(T value) noexcept {
		return value * value;
	}

#pragma endregion

#pragma region Roots

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto cube_root(T value) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::cbrt(x); }; !is_const_invocable<decltype(t), T>)
				return std::cbrt(value);
			else {
				if (value == 0 || value == 1 || value == -1)
					return value;

				const bool negative = value < 0;
				const double target = negative ? -value : value;
				double x = target >= 1 ? target : 1;
				while (true) {
					const double next = (x * 2 + target / (x * x)) / 3;
					if (next == x)
						break;
					x = next;
				}

				return negative ? -x : x;
			}
		}
		return std::cbrt(value);
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto square_root(T value) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::sqrt(x); }; !is_const_invocable<decltype(t), T>)
				return std::sqrt(value);
			else {
				if (value < 0)
					return std::numeric_limits<double>::quiet_NaN();
				if (value == 0 || value == 1)
					return value;

				double low = 0;
				double high = value < 1 ? 1 : value;
				double mid;
				while (true) {
					mid = (low + high) / 2;
					double midSquared = mid * mid;

					if (midSquared > value)
						high = mid;
					else
						low = mid;

					if (high - low < 1e-10)
						break;
				}

				return mid;
			}
		}
		return std::sqrt(value);
	}

#pragma endregion

#pragma region Geometry

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto hypotenuse(T x, T y) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x_, auto y_) { return std::hypot(x_, y_); }; !is_const_invocable<decltype(t), T>)
				return std::hypot(x, y);
			else
				return square_root(x * x + y * y);
		}
		return std::hypot(x, y);
	}

#pragma endregion

#pragma region Trigonometry

	namespace internal {
		// Maximum error is < 1.5e-7 for float, extendable for double
		[[nodiscard]] constexpr static double atan_polynomial(const double z) noexcept {
			double res = 0.0028662257;
			res *= z * z - 0.0161657367;
			res *= z + 0.0429096138;
			res *= z - 0.0752896400;
			res *= z + 0.1065626393;
			res *= z - 0.1420889944;
			res *= z + 0.1999355085;
			res *= z - 0.3333314528;
			res *= z + 1.0;
			return z * res;
		}

		// Maximum error is < 1.5e-7 for float, extendable for double
		[[nodiscard]] constexpr static double atan_approximate(const double x) noexcept {
			if (x < 0.0)
				return -atan_approximate(-x);
			if (x > 1.0)
				return Constants::pi / 2.0 - atan_approximate(1.0 / x);
			return atan_polynomial(x);
		}
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto arccosine(T value) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::acos(x); }; !is_const_invocable<decltype(t), T>)
				return std::acos(value);
			else {
				if (value < T{-1} || value > T{1})
					return std::numeric_limits<T>::quiet_NaN();

				const bool negate = value < T{0};
				const T abs_x = negate ? -value : value;

				T result = T{-0.0187293};
				result *= abs_x + T{0.0742610};
				result *= abs_x + T{-0.2121144};
				result *= abs_x + T{1.5707288};
				result *= square_root(T{1} - abs_x);

				return negate ? Constants::pi - result : result;
			}
		}
		return std::acos(value);
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto arctan2(T y, T x) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto y_, auto x_) { return std::atan2(y_, x_); }; !is_const_invocable<decltype(t), T>)
				return std::atan2(y, x);
			else {
				if (x == 0.0 && y == 0.0)
					return 0.0;
				if (x == 0.0)
					return (y > 0.0) ? (Constants::pi / 2.0) : (-Constants::pi / 2.0);
				if (y == 0.0)
					return (x > 0.0) ? 0.0 : Constants::pi;

				// Reduce to first octant [0, 1] via reciprocal identity
				const double abs_x = (x < 0.0) ? -x : x;
				const double abs_y = (y < 0.0) ? -y : y;

				double angle = (abs_y <= abs_x)
					               ? internal::atan_polynomial(abs_y / abs_x)
					               : (Constants::pi / 2.0) - internal::atan_polynomial(abs_x / abs_y);

				// Adjust for quadrant
				if (x < 0.0)
					angle = Constants::pi - angle;
				if (y < 0.0)
					angle = -angle;

				return T(angle);
			}
		}
		return std::atan2(y, x);
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto cosine(T value) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::cos(x); }; !is_const_invocable<decltype(t), T>)
				return std::cos(value);
			else {
				while (value > Constants::pi)
					value -= Constants::pies;
				while (value < -Constants::pi)
					value += Constants::pies;

				double sum = 1.0;
				double term = 1.0;
				const double value2 = value * value;
				for (int i = 2; i <= 20; i += 2) {
					term *= -value2 / (i * (i - 1));
					sum += term;
				}

				return sum;
			}
		}
		return std::cos(value);
	}

	template<typename T>
		requires std::is_fundamental_v<T>
	[[nodiscard]] constexpr static auto sine(T value) noexcept {
		if consteval {
			if constexpr (constexpr auto t = [](auto x) { return std::sin(x); }; !is_const_invocable<decltype(t), T>)
				return std::sin(value);
			else {
				while (value > Constants::pi)
					value -= Constants::pies;
				while (value < -Constants::pi)
					value += Constants::pies;

				double sum = value;
				double term = value;
				const double value2 = value * value;
				for (int i = 2; i <= 20; i += 2) {
					term *= -value2 / (i * (i - 1));
					sum += term;
				}

				return sum;
			}
		}
		return std::sin(value);
	}

#pragma endregion

	constexpr uint64_t sum_proper_divisors(const uint64_t value) noexcept {
		if (value <= 1)
			return 0;

		uint64_t sum = 1; // 1 is always a proper divisor for n > 1

		const uint64_t root = square_root(value);
		for (uint64_t i = 2; i <= root; ++i) {
			if (value % i == 0) {
				sum += i;
				if (const uint64_t pair = value / i; pair != i)
					sum += pair;
			}
		}

		return sum;
	}

}