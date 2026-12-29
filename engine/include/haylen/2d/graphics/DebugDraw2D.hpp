#pragma once

#include <concepts>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/DebugDrawProvider.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::text {
class FontFamily;
}

namespace haylen::graphics2d {

class Renderer2D;

// The debug drawing of the open canvas of the 2D renderer, which draws the primitives at `x` and `y` with the draw order it holds, and its labels in the family it holds. A draw that the renderer refuses, such as for a value of the draw order, is logged as an engine error, and the drawing leaves out what comes after it.
class DebugDraw2D final : public debug::DebugDrawProvider {
  public:
    // Throws `std::logic_error` when no canvas is open.
    DebugDraw2D(Renderer2D& drawing, text::FontFamily& labels, const DrawOrder2D& drawOrder);

    [[nodiscard]] debug::DrawingDestination getDestination() noexcept override {
        return destination;
    }
    [[nodiscard]] float getUnitSize() noexcept override {
        return unitSize;
    }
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
    text::FontFamily& family;
    DrawOrder2D order;
    debug::DrawingDestination destination;
    float unitSize;
    bool refused = false;

    [[nodiscard]] static debug::DrawingDestination findDestination(const Renderer2D& renderer);

    // Runs a draw unless the renderer refused one before.
    template <std::invocable Draw> void run(std::string_view entry, const Draw& draw) noexcept;
    void drawPoints(std::span<const HaylenVec3> points, bool closed, float thickness, math::Color color);

    // The points of the last polyline in 2D, which the next one reuses.
    std::vector<math::Vec2> flat;
};

} // namespace haylen::graphics2d
