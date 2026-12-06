#pragma once

namespace Algorithms {

    // Fast 1D AAN DCT-II on 8 floats (in-place)
    // Note: Output is scaled; see post-scaling note below for exact orthonormal values
    constexpr void aan_dct1d_8(float* const d) noexcept {
        constexpr float c4 = 0.707106781f; // cos(4 * pi / 16)
        constexpr float c6 = 0.382683432f; // cos(6 * pi / 16)
        //constexpr float s6 = 0.923879533f; // sin(6 * pi / 16)
        constexpr float c2 = 0.541196100f; // sqrt(2) * cos(2 * pi / 16)
        constexpr float s2 = 1.306562965f; // sqrt(2) * sin(2 * pi / 16)

        // Stage 1: Butterfly additions/subtractions
        const float t0 = d[0] + d[7], t7 = d[0] - d[7];
        const float t1 = d[1] + d[6], t6 = d[1] - d[6];
        const float t2 = d[2] + d[5], t5 = d[2] - d[5];
        const float t3 = d[3] + d[4], t4 = d[3] - d[4];

        // Stage 2: Even part
        const float e0 = t0 + t3, e3 = t0 - t3;
        const float e1 = t1 + t2, e2 = t1 - t2;

        d[0] = e0 + e1;
        d[4] = e0 - e1;

        const float z1 = (e2 + e3) * c4;
        d[2] = e3 + z1;
        d[6] = e3 - z1;

        // Stage 3: Odd part
        const float o0 = t4 + t5;
        const float o1 = t5 + t6;
        const float o2 = t6 + t7;

        const float z5 = (o0 - o2) * c6;
        const float z2 = o0 * c2 + z5;
        const float z4 = o2 * s2 + z5;
        const float z3 = o1 * c4;

        const float z11 = t7 + z3;
        const float z13 = t7 - z3;

        d[5] = z13 + z2;
        d[3] = z13 - z2;
        d[1] = z11 + z4;
        d[7] = z11 - z4;
    }

    // 2D 8x8 AAN DCT (in-place on a contiguous 64-float block)
    constexpr void dct8x8(float* const block) noexcept {
        // 1. Row pass
        for (int row = 0; row < 8; ++row)
            aan_dct1d_8(block + row * 8);

        // 2. Column pass
        float columns[8]{};
        for (int column = 0; column < 8; ++column) {
            for (int row = 0; row < 8; ++row)
                columns[row] = block[row * 8 + column];

            aan_dct1d_8(columns);

            for (int row = 0; row < 8; ++row)
                block[row * 8 + column] = columns[row];
        }
    }

}