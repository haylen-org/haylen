#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// What a group shows of what it drew: its colors graded through one color matrix, blurred over a radius and with a drop shadow under it. The functions of a filter, such as `brightness`, `saturate` or `blur`, fold into it in their order, so the renderer pays for a list of functions as for one matrix, one blur and one shadow. Distances are in units of the canvas.
struct Filter2D {
    // A matrix of four rows of five numbers that takes a straight color, not premultiplied by its alpha, to a new one: each row gives the red, green, blue or alpha of the result as the sum of the red, green, blue and alpha of the color, each by its number, and the fifth number. Results stay from 0 to 1.
    struct ColorMatrix {
        std::array<float, 20> values{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F};

        // Returns the matrix that applies this one and then the next one.
        [[nodiscard]] ColorMatrix then(const ColorMatrix& next) const noexcept;

        // Returns the color the matrix makes of a straight color.
        [[nodiscard]] math::Color apply(math::Color color) const noexcept;
        [[nodiscard]] bool isIdentity() const noexcept;

        friend bool operator==(const ColorMatrix&, const ColorMatrix&) = default;
    };

    // A shadow of the shape of the group, moved by its offset and blurred over its radius, in its color, under the group.
    struct DropShadow {
        math::Vec2 offset{};
        float blur = 0.0F;
        math::Color color = math::Color::black();

        friend bool operator==(const DropShadow&, const DropShadow&) = default;
    };

    // The functions of a filter. The amounts of `brightness`, `contrast` and `saturate` scale, where 1 keeps the colors, those of `grayscale`, `invert` and `sepia` go from 0, which keeps the colors, to 1, `hueRotate` turns hues by an angle in radians, `blur` blurs over a radius, and `colorMatrix` applies its matrix.
    enum class Kind : std::uint8_t {
        Blur,
        Brightness,
        Contrast,
        Saturate,
        Grayscale,
        HueRotate,
        Invert,
        Sepia,
        DropShadow,
        ColorMatrix,
    };

    // One function of a filter: its kind, its amount, and the shadow or the matrix that `dropShadow` and `colorMatrix` take.
    struct Function {
        Kind kind = Kind::Brightness;
        float amount = 1.0F;
        DropShadow shadow{};
        ColorMatrix matrix{};

        friend bool operator==(const Function&, const Function&) = default;
    };

    ColorMatrix colors{};
    float blur = 0.0F;
    std::optional<DropShadow> dropShadow;

    // Folds a function into the filter: a color function grades the colors after those before it, blurs add up as one blur whose radius is the root of the sum of their squares, as Gaussian blurs do, and the drop shadow falls under the blurred group. Throws `std::invalid_argument` for a negative or not finite amount, blur or color, an amount of `grayscale`, `invert` or `sepia` past 1, or a second drop shadow.
    void add(const Function& function);

    // Returns the filter that the functions make in their order.
    [[nodiscard]] static Filter2D fold(std::span<const Function> functions);

    // Returns the matrix of a color function, or the identity for `blur` and `dropShadow`, which change no color.
    [[nodiscard]] static ColorMatrix getMatrix(const Function& function) noexcept;

    // Whether the filter changes nothing, which a group without one composites as it is.
    [[nodiscard]] bool isEmpty() const noexcept {
        return colors.isIdentity() && blur == 0.0F && !dropShadow;
    }

    [[nodiscard]] static std::optional<Kind> kindFromName(std::string_view name) noexcept;
    [[nodiscard]] static std::string_view kindName(Kind value) noexcept;

    static constexpr std::array<std::pair<std::string_view, Kind>, 10> kKindNames{{
        {"blur", Kind::Blur},
        {"brightness", Kind::Brightness},
        {"contrast", Kind::Contrast},
        {"saturate", Kind::Saturate},
        {"grayscale", Kind::Grayscale},
        {"hueRotate", Kind::HueRotate},
        {"invert", Kind::Invert},
        {"sepia", Kind::Sepia},
        {"dropShadow", Kind::DropShadow},
        {"colorMatrix", Kind::ColorMatrix},
    }};

    friend bool operator==(const Filter2D&, const Filter2D&) = default;
};

} // namespace haylen::graphics2d
