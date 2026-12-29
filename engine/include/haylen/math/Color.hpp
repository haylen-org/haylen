#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace haylen::math {

// A color whose red, green and blue are encoded with the curve of sRGB, the form that people pick and that images store, unless a function says it holds linear light. The channels of an HDR color go above 1.
struct Color {
    // Hue, saturation and value of a color, with the hue in radians like `fromHsv`.
    struct Hsv {
        float hue = 0.0F;
        float saturation = 0.0F;
        float value = 0.0F;
        float alpha = 1.0F;
    };

    float r = 1.0F;
    float g = 1.0F;
    float b = 1.0F;
    float a = 1.0F;

    [[nodiscard]] static constexpr Color white() noexcept {
        return {1.0F, 1.0F, 1.0F, 1.0F};
    }
    [[nodiscard]] static constexpr Color black() noexcept {
        return {0.0F, 0.0F, 0.0F, 1.0F};
    }
    [[nodiscard]] static constexpr Color transparent() noexcept {
        return {0.0F, 0.0F, 0.0F, 0.0F};
    }

    [[nodiscard]] static constexpr Color fromRgba8(std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha = 255) noexcept {
        return {static_cast<float>(red) / 255.0F, static_cast<float>(green) / 255.0F, static_cast<float>(blue) / 255.0F, static_cast<float>(alpha) / 255.0F};
    }

    // Reads alpha, red, green and blue from the highest byte to the lowest, the order of the digits of `#AARRGGBB`.
    [[nodiscard]] static constexpr Color fromHex(std::uint32_t aarrggbb) noexcept {
        return fromRgba8(static_cast<std::uint8_t>((aarrggbb >> 16U) & 0xFFU), static_cast<std::uint8_t>((aarrggbb >> 8U) & 0xFFU), static_cast<std::uint8_t>(aarrggbb & 0xFFU), static_cast<std::uint8_t>((aarrggbb >> 24U) & 0xFFU));
    }

    // Parses `#RRGGBB` and `#AARRGGBB`, the notations used by Tiled, with or without the hash.
    [[nodiscard]] static std::optional<Color> parse(std::string_view text) noexcept;
    // Returns the encoded form of a color of linear light, the inverse of `getLinear`.
    [[nodiscard]] static Color fromLinear(const Color& linear) noexcept;
    // Returns the color of the light of a black body at `kelvin`, from the red of a candle near 1900 to the blue of a clear sky above 10000, with the largest channel at 1 and the channels that fall outside the gamut of sRGB at 0. Throws `std::invalid_argument` for a temperature outside 1667 to 25000 kelvin.
    [[nodiscard]] static Color fromTemperature(float kelvin);
    // The hue is an angle in radians around the circle of hues, so 0 is red, a third of a turn is green and values outside a turn wrap around.
    [[nodiscard]] static Color fromHsv(float hue, float saturation, float value, float alpha = 1.0F) noexcept;

    [[nodiscard]] static constexpr Color lerp(const Color& from, const Color& to, float t) noexcept {
        const float keep = 1.0F - t;
        return {from.r * keep + to.r * t, from.g * keep + to.g * t, from.b * keep + to.b * t, from.a * keep + to.a * t};
    }

    // Interpolates hue, saturation, value and alpha, taking the shorter way around the hue circle, so red to blue passes through magenta instead of gray.
    [[nodiscard]] static Color lerpHsv(const Color& from, const Color& to, float t) noexcept;

    [[nodiscard]] Hsv toHsv() const noexcept;

    // Returns the channels in linear light, where amounts of light add up, keeping the alpha.
    [[nodiscard]] Color getLinear() const noexcept;

    // The relative luminance of the color in linear light, from 0 for black to 1 for white and above 1 for an HDR color, which the contrast rules of accessibility read.
    [[nodiscard]] float getLuminance() const noexcept;

    // The ratio of the luminances of two colors, from 1 to 21, which the contrast rules of accessibility ask to be at least 4.5 for text on its background and 3 for large text.
    [[nodiscard]] static float contrast(const Color& first, const Color& second) noexcept;

    // Whether every channel is a finite number, one above 1 too.
    [[nodiscard]] bool isFinite() const noexcept {
        return std::isfinite(r) && std::isfinite(g) && std::isfinite(b) && std::isfinite(a);
    }

    // Whether white reads better on the color than black, the color then being dark.
    [[nodiscard]] bool isDark() const noexcept;

    // Black or white, whichever has the higher contrast on the color, with the alpha of the color.
    [[nodiscard]] Color getContrastingColor() const noexcept;

    [[nodiscard]] constexpr bool operator==(const Color&) const noexcept = default;

    [[nodiscard]] constexpr Color operator*(const Color& other) const noexcept {
        return {r * other.r, g * other.g, b * other.b, a * other.a};
    }

    // Scales red, green and blue and keeps the alpha, such as a light color made brighter than white.
    [[nodiscard]] constexpr Color operator*(float factor) const noexcept {
        return {r * factor, g * factor, b * factor, a};
    }

    [[nodiscard]] constexpr Color withAlpha(float alpha) const noexcept {
        return {r, g, b, alpha};
    }
    [[nodiscard]] constexpr Color getPremultiplied() const noexcept {
        return {r * a, g * a, b * a, a};
    }

    // Packs the color as RGBA8 bytes in memory order, the layout of UBYTE4N vertex attributes.
    [[nodiscard]] constexpr std::uint32_t toRgba8() const noexcept {
        return toByte(r) | (toByte(g) << 8U) | (toByte(b) << 16U) | (toByte(a) << 24U);
    }

    // Formats the color as `#AARRGGBB`, which `parse` reads back.
    [[nodiscard]] std::string toHex() const;

  private:
    // A channel that is not a number has no byte of its own, so it packs as 0.
    [[nodiscard]] static constexpr std::uint32_t toByte(float component) noexcept {
        return component > 0.0F ? static_cast<std::uint32_t>(std::min(component, 1.0F) * 255.0F + 0.5F) : 0U;
    }
};

} // namespace haylen::math
