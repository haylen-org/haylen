#pragma once

#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/DrawOrder.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/DebugDrawProvider.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::text {
class Font;
}

namespace haylen::graphics2d {

class Renderer2D;

// The debug drawing of the open canvas of the 2D renderer, which draws the primitives at `x` and `y` with the draw order it holds, and its labels in the font it holds.
class DebugDraw2D final : public debug::DebugDrawProvider {
  public:
    DebugDraw2D(Renderer2D& drawing, text::Font& labels, const DrawOrder& drawOrder) noexcept : renderer(drawing), font(labels), order(drawOrder) {}

    [[nodiscard]] debug::DrawingDestination getDestination() noexcept override;
    [[nodiscard]] float getUnitSize() noexcept override;
    void drawLine(math::Vec3 from, math::Vec3 to, float thickness, math::Color color) noexcept override;
    void drawPolyline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept override;
    void drawOutline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept override;
    void drawCircle(math::Vec3 center, float radius, math::Color color) noexcept override;
    void drawRing(math::Vec3 center, float radius, float thickness, math::Color color) noexcept override;
    void drawArc(math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, math::Color color) noexcept override;

    // Draws the text centered above the point.
    void drawText(math::Vec3 position, std::string_view text, float size, math::Color color) noexcept override;

    // A canvas draws its debug drawings over everything it holds, so it has no depth to test.
    void setDepthTest(bool) noexcept override {}

  private:
    Renderer2D& renderer;
    text::Font& font;
    DrawOrder order;

    void drawPoints(std::span<const HaylenVec3> points, bool closed, float thickness, math::Color color);

    // The points of the last polyline in 2D, which the next one reuses.
    std::vector<math::Vec2> flat;
};

} // namespace haylen::graphics2d
