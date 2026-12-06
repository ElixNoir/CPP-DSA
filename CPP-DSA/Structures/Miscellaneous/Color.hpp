#pragma once

#include <cstdint>

struct RGBA {

    using Self = RGBA;

    uint8_t r, g, b, a;

#pragma region Constructors & Destructors

    constexpr RGBA(const uint8_t r, const uint8_t g, const uint8_t b, const uint8_t a)
    noexcept : r{r}, g{g}, b{b}, a{a} {}

    /*
    constexpr RGBA(const uint32_t newData)
        noexcept : data(newData) {}

    constexpr RGBA(const uint8_t r, const uint8_t g, const uint8_t b, const uint8_t a)
        noexcept : data(static_cast<uint32_t>(a << 24)
            | static_cast<uint32_t>(b << 16) | static_cast<uint32_t>(g << 8) | static_cast<uint32_t>(r)) {}
    */

#pragma endregion

#pragma region Methods

    [[nodiscard]] constexpr Self blend(const Self other) const noexcept {
        const uint8_t inverseAlpha = (255 - a);
        return Self{
            static_cast<uint8_t>(other.r + r * inverseAlpha),
            static_cast<uint8_t>(other.g + g * inverseAlpha),
            static_cast<uint8_t>(other.b + b * inverseAlpha),
            static_cast<uint8_t>(other.a + a * inverseAlpha)
        };
    }

    /*
    [[nodiscard]] constexpr Self premultiplied() const noexcept {
        return Self{ .r = static_cast<uint8_t>(r * a), .g = static_cast<uint8_t>(g * a), .b = static_cast<uint8_t>(b * a), .a = a };
    }
    */

#pragma endregion

};
