#pragma once

#include "../Memory/swap.hpp"

namespace Constants {

    const static int leonardo_numbers[] = {
        1, 1, 3, 5, 9, 15, 25, 41, 67, 109, 177, 287, 465, 753, 1219, 1973,
        3193, 5167, 8361, 13529, 21891, 35421, 57313, 92735, 150049, 242785,
        392835, 635621, 1028457, 1664079, 2692537
    };

}

namespace Algorithms {

    constexpr static void sift(int* const data, int root, const int length, int p) noexcept {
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

    constexpr static void trinkle(int* const data, int root, const int length, int p, unsigned long q) noexcept {
        while (q != 1) {
            const int r = root - Constants::leonardo_numbers[p];
            if (data[r] <= data[root])
                break;

            swap(data[root], data[r]);
            root = r;

            unsigned long mask = 1UL << p;
            while ((q & mask) == 0) {
                mask >>= 1;
                p--;
            }

            q &= ~mask;
        }
        sift(data, root, length, p);
    }

    constexpr static void smoothsort(int* const data, const int length) noexcept {
        unsigned long q = 1;
        int p = 1;

        for (int root = 0; root < length; ++root) {
            if ((q & 3) == 3) {
                sift(data, root, length, p);
                q >>= 2;
                p += 2;
            } else {
                if (Constants::leonardo_numbers[p - 1] == 1)
                    trinkle(data, root, length, p, q);
                else
                    sift(data, root, length, p);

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

        for (int root = length - 1; root >= 0; root--) {
            if (p == 1) {
                q >>= 1;
                ++p;
            } else {
                q >>= (p - 1);
                p += 2;
            }
            trinkle(data, root, length, p, q);
        }
    }

}