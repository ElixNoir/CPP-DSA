#pragma once

#include "../Memory/swap.hpp"

namespace Constants {

    const int leonardo_numbers[] = {
        1, 1, 3, 5, 9, 15, 25, 41, 67, 109, 177, 287, 465, 753, 1219, 1973,
        3193, 5167, 8361, 13529, 21891, 35421, 57313, 92735, 150049, 242785,
        392835, 635621, 1028457, 1664079, 2692537
    };

}

namespace Algorithms {

    constexpr void sift(int* const data, int root, int p) noexcept {
        while (p > 1) {
            const int right = root - 1;
            if (const int left = right - Constants::leonardo_numbers[p - 2];
                data[root] < data[left] || data[root] < data[right]) {
                if (data[left] > data[right]) {
                    swap(data[root], data[left]);
                    root = left;
                    --p;
                } else {
                    swap(data[root], data[right]);
                    root = right;
                    p -= 2;
                }
            }
            else
                break;
        }
    }

    constexpr void trinkle(int* const data, int root, int p, unsigned long q) noexcept {
        while (q != 1) {
            const int newRoot = root - Constants::leonardo_numbers[p];
            if (data[newRoot] <= data[root])
                break;

            swap(data[root], data[newRoot]);
            root = newRoot;

            unsigned long mask = 1UL << p;
            while ((q & mask) == 0) {
                mask >>= 1;
                p--;
            }

            q &= ~mask;
        }
        sift(data, root, p);
    }

    /// @details Runtime requirements(s): @p data + (0...@p count) is not undefined behavior
    /// @details Runtime suggestion(s): @p count >= 2
    constexpr void smoothsort(int* const data, const int count) noexcept {
        unsigned long q = 1;
        int p = 1;

        for (int root = 0; root < count; ++root) {
            if ((q & 3) == 3) {
                sift(data, root, p);
                q >>= 2;
                p += 2;
            } else {
                if (Constants::leonardo_numbers[p - 1] == 1)
                    trinkle(data, root, p, q);
                else
                    sift(data, root, p);

                if (p == 1) {
                    q <<= 1;
                    --p;
                } else {
                    q <<= (p - 1);
                    p -= 2;
                }
            }
            q |= 1;
        }

        for (int root = count - 1; root >= 0; root--) {
            if (p == 1) {
                q >>= 1;
                ++p;
            } else {
                q >>= (p - 1);
                p += 2;
            }
            trinkle(data, root, p, q);
        }
    }

}