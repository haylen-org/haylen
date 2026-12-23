#pragma once

#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Draws the shape of a light with the lines of a debug drawing: the disk and the rays of a sun, the sphere that a point light reaches, the cone of a spot light, the rectangle of an area light with the way it shines, and a small mark for the lights that light every side.
class LightDrawing3D final {
  public:
    LightDrawing3D() = delete;

    // The options are those that a render world holds, whose direction and width axis have a length of one.
    static void draw(DebugDraw3D& target, const RenderWorld3D::LightOptions& light, math::Color color, const DebugDraw3D::Style& style);

  private:
    // The meters of the mark of a light without a size of its own and of the arrow that shows where a light shines.
    static constexpr float kMark = 0.25F;
    static constexpr float kArrow = 1.0F;

    static void drawSun(DebugDraw3D& target, const RenderWorld3D::LightOptions& light, math::Color color, const DebugDraw3D::Style& style);
    static void drawCone(DebugDraw3D& target, const RenderWorld3D::LightOptions& light, math::Color color, const DebugDraw3D::Style& style);
    static void drawRectangle(DebugDraw3D& target, const RenderWorld3D::LightOptions& light, math::Color color, const DebugDraw3D::Style& style);

    // A direction of a length of one across another one.
    [[nodiscard]] static math::Vec3 getAcross(math::Vec3 direction);
};

} // namespace haylen::graphics3d
