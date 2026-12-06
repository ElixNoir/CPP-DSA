#pragma once

#include "Math/Math.hpp"
#include "Utilities/Miscellaneous.hpp"

#include <cmath>
#include <cstddef>

namespace Algorithms {

    // Precomputes the N x N orthogonal DCT-II basis matrix
    constexpr void initialize_dct_matrix(double* const RESTRICT basis, const std::size_t count) noexcept {
        const double scale0 = std::sqrt(1.0 / static_cast<double>(count));
        const double scale  = std::sqrt(2.0 / static_cast<double>(count));
        for (std::size_t k = 0; k < count; ++k) {
            const double alpha = (k == 0) ? scale0 : scale;
            for (std::size_t i = 0; i < count; ++i)
                basis[k * count + i] = alpha * Math::cosine(Constants::pi
                        * (2.0 * static_cast<double>(i) + 1.0)
                        * static_cast<double>(k)
                        / (2.0 * static_cast<double>(count)));
        }
    }

    // Applies 1D DCT-II to a single vector of length N
    constexpr void discrete_cosine_transform(
        const double* const RESTRICT in,
        double* const RESTRICT out,
        const double* const RESTRICT basis,
        const std::size_t count
    ) noexcept {
        for (std::size_t k = 0; k < count; ++k) {
            double sum = 0.0;

            const double* const row = basis + k * count;
            for (std::size_t index = 0; index < count; ++index)
                sum += in[index] * row[index];

            out[k] = sum;
        }
    }

}