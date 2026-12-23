#pragma once

#include <array>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/ui/motion/Transition.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "haylen/ui/style/StyleProperty.hpp"

namespace haylen::ui {

// How the look of a part moves from one style to another: every property and every style property of the kind becomes a list of numbers that move one by one, and what has no number between two looks switches halfway. Colors move in Oklab with premultiplied alpha, gradients stop by stop over the stops of both, shadow lists padded with transparent shadows to one length, lengths side by side and corner by corner, corner shapes through the exponent of a superellipse, polygons through the morph between them, and the transform by its move and its scale.
class Interpolation final {
  public:
    using Part = ResolvedStyle::Part;

    // The exponent of the superellipse that a continuous corner moves through, which a continuous corner is close to.
    static constexpr float kContinuousExponent = 5.0F;

    // Blends two colors in Oklab with premultiplied alpha, so a change from blue to yellow never passes through gray and a color that fades in keeps its hue.
    [[nodiscard]] static math::Color lerpColor(math::Color from, math::Color to, float share) noexcept;

    // The lightness, the two axes of Oklab, each multiplied by the alpha, and the alpha of a color.
    [[nodiscard]] static std::array<float, 4> toOklab(math::Color color) noexcept;
    [[nodiscard]] static math::Color fromOklab(const std::array<float, 4>& lab) noexcept;

    // Gives two looks of a property lists of one shape, so their numbers pair one by one: the shorter list of shadows takes transparent copies of the shadows of the longer, gradients take the stops of both, and two polygons take the morph between them.
    static void align(Part& first, Part& second, Transition::Property property);

    // Appends the numbers of a property of a part that the other part holds too, in an order that two aligned parts share.
    static void gather(const Part& part, const Part& other, Transition::Property property, std::vector<float>& numbers);

    // Writes a property of `out` from the numbers that `gather` lists for `from` and `to`, and takes what has no number from `to` once `switched` and from `from` before.
    static void scatter(std::span<const float> numbers, const Part& from, const Part& to, bool switched, Transition::Property property, Part& out);

    // Appends the numbers of the value of a style property of the kind, a color or a number, and writes that value from them.
    static void gatherStyleProperty(const StyleProperty::Resolved& value, bool color, std::vector<float>& numbers);
    static void scatterStyleProperty(std::span<const float> numbers, bool color, StyleProperty::Resolved& out);

    // The exponent of the superellipse that a corner shape follows, where 2 is round and 1 cut.
    [[nodiscard]] static float toExponent(const graphics2d::Box2D::Corner& corner) noexcept;

  private:
    class Reader final {
      public:
        explicit Reader(std::span<const float> source) noexcept : numbers(source) {}

        [[nodiscard]] float take() noexcept;
        [[nodiscard]] math::Vec2 takeVec2() noexcept;
        [[nodiscard]] math::Color takeColor() noexcept;
        [[nodiscard]] math::Insets takeInsets() noexcept;

      private:
        std::span<const float> numbers;
        std::size_t place = 0;
    };

    static void addColor(math::Color color, std::vector<float>& numbers);
    static void addInsets(const math::Insets& insets, std::vector<float>& numbers);
    static void addGradient(const graphics::Gradient& gradient, std::vector<float>& numbers);
    static void addLength(const std::optional<float>& length, const std::optional<float>& other, std::vector<float>& numbers);
    [[nodiscard]] static graphics::Gradient readGradient(Reader& reader, const graphics::Gradient& shape);
    static void readLength(Reader& reader, const std::optional<float>& from, const std::optional<float>& to, bool switched, std::optional<float>& out) noexcept;
    static void alignGradients(std::optional<graphics::Gradient>& first, math::Color firstColor, std::optional<graphics::Gradient>& second, math::Color secondColor);
    [[nodiscard]] static graphics::Gradient resample(const graphics::Gradient& gradient, std::span<const float> offsets);
    [[nodiscard]] static graphics::Gradient solid(const graphics::Gradient& shape, math::Color color);
    [[nodiscard]] static graphics::Gradient copyShape(graphics::Gradient gradient, const graphics::Gradient& shape);
    static void alignPolygons(Part& first, Part& second);
    static void alignShadows(std::vector<graphics2d::Box2D::Shadow>& first, const std::vector<graphics2d::Box2D::Shadow>& second);
    [[nodiscard]] static bool isLength(const std::optional<float>& length) noexcept;
    [[nodiscard]] static float toLinear(float channel) noexcept;
    [[nodiscard]] static float toSrgb(float channel) noexcept;
    static void gatherBox(const Part& part, const Part& other, Transition::Property property, std::vector<float>& numbers);
    static void scatterBox(Reader& reader, const Part& from, const Part& to, bool switched, Transition::Property property, Part& out);
    static void gatherLayout(const Part& part, const Part& other, Transition::Property property, std::vector<float>& numbers);
    static void scatterLayout(Reader& reader, const Part& from, const Part& to, bool switched, Transition::Property property, Part& out);
};

} // namespace haylen::ui
