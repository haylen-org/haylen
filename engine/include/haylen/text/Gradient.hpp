#pragma once

#include <array>
#include <cstddef>
#include <numbers>
#include <span>

#include "haylen/graphics/Gradient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::text {

// The colors that fill the glyphs of a text from stop to stop along a direction across each of its lines, which runs from the top of the line down unless it names another angle. The colors blend premultiplied by their alpha and multiply the color of the text, so the alpha of the text still fades them. Only glyphs of fonts with a distance field fill with a gradient, while bitmap and color glyphs keep their color, and outlines, shadows and glows keep theirs.
class Gradient final {
  public:
    using Stop = graphics::Gradient::Stop;

    // The text shader reads the stops of every glyph from one record, which holds up to four.
    static constexpr std::size_t kMaxStops = 4;
    static constexpr float kDown = std::numbers::pi_v<float> * 0.5F;

    // Throws `std::invalid_argument` without stops, with more than four, for offsets out of 0 to 1 or out of order, or for an angle that is not finite.
    explicit Gradient(std::span<const Stop> gradientStops, float gradientAngle = kDown);

    // Spreads the colors evenly from 0 to 1.
    [[nodiscard]] static Gradient fromColors(std::span<const math::Color> colors, float gradientAngle = kDown);

    // How the gradient runs over an area, such as the box of a line: its position at a point is `base + dot(point, slope)`, which reaches 0 and 1 at the corners of the area furthest along its direction, and 0.5 everywhere on an area without an extent along it.
    struct Line {
        math::Vec2 slope{};
        float base = 0.5F;
    };

    [[nodiscard]] Line getLine(const math::Rect2D& area) const noexcept;

    // The color at a position, as `graphics::Gradient::getColor` blends the stops.
    [[nodiscard]] math::Color getColor(float position) const noexcept {
        return graphics::Gradient::getColor(getStops(), position);
    }

    [[nodiscard]] std::span<const Stop> getStops() const noexcept {
        return {stops.data(), count};
    }

    // The direction of the gradient in radians clockwise from the x axis.
    [[nodiscard]] float getAngle() const noexcept {
        return angle;
    }
    void setAngle(float value);

  private:
    std::array<Stop, kMaxStops> stops{};
    std::size_t count = 0;
    float angle = kDown;
};

} // namespace haylen::text
