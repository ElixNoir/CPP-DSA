#pragma once

#include "Math.hpp"

struct Dual {

#pragma region Properties

    double value; // f(x)
    double derivative; // f'(x)

#pragma endregion

#pragma region Methods
    
    [[nodiscard]] constexpr Dual sine() const noexcept { return { .value = Algorithms::Math::sine(value), .derivative = Algorithms::Math::cosine(value) * derivative }; }
    [[nodiscard]] constexpr Dual cosine() const noexcept { return { .value = Algorithms::Math::cosine(value), .derivative = -Algorithms::Math::sine(value) * derivative }; }
    
    template <typename Func>
    static double exact_derivative(Func&& f, const double value) {
        return f(Dual{ .value = value, .derivative = 1.0 }).derivative;
    }

#pragma region Operators
    
    constexpr Dual operator+(const Dual other) const { return { .value = value + other.value, .derivative = derivative + other.derivative}; }
    constexpr Dual operator/(const Dual other) const {
        return { .value = value / other.value, .derivative = (derivative * other.value - value * other.derivative) / (other.value * other.value) };
    }
    constexpr Dual operator*(const Dual other) const { return { .value = value * other.value, .derivative = derivative * other.value + value * other.derivative}; }
    constexpr Dual operator-(const Dual other) const { return { .value = value - other.value, .derivative = derivative - other.derivative}; }

#pragma endregion

#pragma endregion

};