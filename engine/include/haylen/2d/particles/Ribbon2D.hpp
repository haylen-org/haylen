#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {
class Renderer2D;
}

namespace haylen::particles2d {

// Draws ribbons through lines of points, from their head to their tail, as trails draw them. A ribbon is a stroke of the renderer with round ends and joins, so its edges fade over one pixel at any width and zoom, and it keeps the widths and colors of its points between draws, so drawing allocates nothing once they have grown.
class Ribbon2D final {
  public:
    // The width and the colors go from the head to the tail, the width along the curve, or evenly without one, and the colors spread evenly, or each at its time, and multiplied by the tint. The texture stretches along the ribbon from the head.
    struct Style {
        float widthStart = 6.0F;
        float widthEnd = 0.0F;
        const math::EasingCurve* widthCurve = nullptr;
        std::span<const math::Color> colors;
        std::span<const float> colorTimes{};
        math::Color tint = math::Color::white();
    };

    // Draws a ribbon through the points, the head first, where `places` gives each point its place along the ribbon from 0 at the head to 1 at the tail. A ribbon needs two points. The head moves on between the points a trail keeps, so the point right behind it can lie closer than the ribbon is wide, and turning on so short a segment would dent the edge, so the head takes the place of such a point.
    void draw(graphics2d::Renderer2D& renderer, std::span<const math::Vec2> points, std::span<const float> places, const Style& style, const graphics::Texture& texture, const graphics2d::DrawOrder2D& order);

    // Returns the color at a place of colors that spread evenly, or lie each at its time, blended between neighbors.
    [[nodiscard]] static math::Color colorAt(std::span<const math::Color> colors, std::span<const float> times, float place) noexcept;

    // Returns the width at a place of the style, which a curve that swings past its ends never takes below 0.
    [[nodiscard]] static float widthAt(const Style& style, float place);

    // Throws `std::invalid_argument` unless the times are none, or one from 0 to 1 for each color in growing order.
    static void checkTimes(std::span<const float> times, std::size_t colors);

  private:
    std::vector<math::Vec2> line;
    std::vector<float> widths;
    std::vector<math::Color> tints;
};

} // namespace haylen::particles2d
