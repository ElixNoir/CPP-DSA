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
        const uint32_t inverseAlpha = 255 - a;
        const uint32_t alpha = static_cast<uint32_t>(a) * 255 + static_cast<uint32_t>(other.a) * inverseAlpha;
        if (alpha == 0)
            return Self{0, 0, 0, 0};

        const auto blendChannel = [alpha, inverseAlpha, this, other](const uint8_t foreground, const uint8_t background) constexpr {
            const uint32_t numerator = static_cast<uint32_t>(foreground) * a * 255
                                     + static_cast<uint32_t>(background) * other.a * inverseAlpha;
            return static_cast<uint8_t>((numerator + alpha / 2) / alpha);
        };
        return Self{
            blendChannel(r, other.r),
            blendChannel(g, other.g),
            blendChannel(b, other.b),
            static_cast<uint8_t>((alpha + 127) / 255)
        };
    }

    /*
    [[nodiscard]] constexpr Self premultiplied() const noexcept {
        return Self{ .r = static_cast<uint8_t>(r * a), .g = static_cast<uint8_t>(g * a), .b = static_cast<uint8_t>(b * a), .a = a };
    }
    */

#pragma endregion

};
