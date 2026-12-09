#pragma once

#include <concepts>

#include "Aggregation.hpp"
#include "Math.hpp"

namespace Algorithms::Calculus {

    template <std::floating_point T, typename Func>
    constexpr T derivative_at(Func&& f, const T x, const T h = T{1e-6}) {
        const T step = h * Aggregation::maximum(T{1}, Math::absolute_value(x));
        return (f(x + step) - f(x - step)) / (T{2} * step);
    }

}
