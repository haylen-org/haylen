#pragma once

#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DebugDrawProvider.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// Draws what a mesh or a crowd draws in its own points into the debug drawing of a view, moved to where it lies in the tree of its world, and never allocates.
class PlacedDrawing3D final : public debug::DebugDrawProvider {
  public:
    PlacedDrawing3D(const debug::DebugDrawClient& drawing, math::Vec3 distance) noexcept : target(drawing), offset(distance) {}

    [[nodiscard]] debug::DrawingDestination getDestination() noexcept override;
    [[nodiscard]] float getUnitSize() noexcept override;
    void drawLine(math::Vec3 from, math::Vec3 to, float thickness, math::Color color) noexcept override;
    void drawPolyline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept override;
    void drawOutline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept override;
    void drawCircle(math::Vec3 center, float radius, math::Color color) noexcept override;
    void drawRing(math::Vec3 center, float radius, float thickness, math::Color color) noexcept override;
    void drawArc(math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, math::Color color) noexcept override;
    void drawText(math::Vec3 position, std::string_view text, float size, math::Color color) noexcept override;
    void setDepthTest(bool enabled) noexcept override;

  private:
    debug::DebugDrawClient target;
    math::Vec3 offset;
};

} // namespace haylen::navigation3d
