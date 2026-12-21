#pragma once

#include <box2d/box2d.h>

#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics2d {

// Draws the shapes, joints and contacts of a Box2D world into a debug drawing, in world units, with lines of the same width on the screen at any zoom.
class PhysicsDebugDraw2D final {
  public:
    PhysicsDebugDraw2D(debug::DebugDrawClient destination, float pixelsPerMeter) noexcept : target(destination), scale(pixelsPerMeter) {}

    void draw(b2WorldId world);

  private:
    static constexpr float kLineWidth = 2.0F;

    [[nodiscard]] static math::Color toColor(b2HexColor color) noexcept;
    [[nodiscard]] math::Vec3 toPixels(b2Vec2 value) const noexcept;
    void drawOutline(b2Transform transform, const b2Vec2* vertices, int count, b2HexColor color);

    static void drawPolygon(b2Transform transform, const b2Vec2* vertices, int count, b2HexColor color, void* context);
    static void drawSolidPolygon(b2Transform transform, const b2Vec2* vertices, int count, float radius, b2HexColor color, void* context);
    static void drawCircle(b2Vec2 center, float radius, b2HexColor color, void* context);
    static void drawSolidCircle(b2Transform transform, b2Vec2 center, float radius, b2HexColor color, void* context);
    static void drawSolidCapsule(b2Vec2 first, b2Vec2 second, float radius, b2HexColor color, void* context);
    static void drawLine(b2Vec2 first, b2Vec2 second, b2HexColor color, void* context);
    static void drawPoint(b2Vec2 point, float size, b2HexColor color, void* context);

    debug::DebugDrawClient target;
    float scale;
    float lineWidth = kLineWidth;

    // The corners of the last outline, which the next one reuses.
    std::vector<HaylenVec3> points;
};

} // namespace haylen::physics2d
