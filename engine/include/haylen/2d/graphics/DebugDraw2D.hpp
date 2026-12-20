#pragma once

#include <span>
#include <vector>

#include "haylen/2d/graphics/DrawOrder.hpp"
#include "haylen/debug/DebugDraw.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

class Renderer2D;

// The debug drawing of the open canvas of the 2D renderer, which draws the primitives at `x` and `y` with the draw order it holds.
class DebugDraw2D final : public debug::DebugDraw {
  public:
    DebugDraw2D(Renderer2D& drawing, const DrawOrder& drawOrder) noexcept : renderer(drawing), order(drawOrder) {}

    [[nodiscard]] Destination getDestination() const override;
    [[nodiscard]] float getUnitSize() const override;
    void drawLine(math::Vec3 from, math::Vec3 to, float thickness, math::Color color) override;
    void drawPolyline(std::span<const math::Vec3> points, bool closed, float thickness, math::Color color) override;
    void drawCircle(math::Vec3 center, float radius, math::Color color) override;
    void drawRing(math::Vec3 center, float radius, float thickness, math::Color color) override;
    void drawArc(math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, math::Color color) override;

  private:
    Renderer2D& renderer;
    DrawOrder order;

    // The points of the last polyline in 2D, which the next one reuses.
    std::vector<math::Vec2> flat;
};

} // namespace haylen::graphics2d
