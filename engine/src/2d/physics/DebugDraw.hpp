#pragma once

#include <box2d/box2d.h>

#include "haylen/2d/graphics/DrawOrder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {
class Renderer2D;
}

namespace haylen::physics2d {

// Draws the shapes, joints and contacts of a Box2D world with the 2D renderer, in world units, with lines of the same width on the screen at any zoom.
class DebugDraw final {
  public:
    DebugDraw(graphics2d::Renderer2D& target, const graphics2d::DrawOrder& drawOrder, float pixelsPerMeter) noexcept : renderer(target), order(drawOrder), scale(pixelsPerMeter) {}

    void draw(b2WorldId world);

  private:
    static constexpr float kLineWidth = 2.0F;

    [[nodiscard]] static math::Color toColor(b2HexColor color) noexcept;
    [[nodiscard]] math::Vec2 toPixels(b2Vec2 value) const noexcept;

    static void drawPolygon(b2Transform transform, const b2Vec2* vertices, int count, b2HexColor color, void* context);
    static void drawSolidPolygon(b2Transform transform, const b2Vec2* vertices, int count, float radius, b2HexColor color, void* context);
    static void drawCircle(b2Vec2 center, float radius, b2HexColor color, void* context);
    static void drawSolidCircle(b2Transform transform, b2Vec2 center, float radius, b2HexColor color, void* context);
    static void drawSolidCapsule(b2Vec2 first, b2Vec2 second, float radius, b2HexColor color, void* context);
    static void drawLine(b2Vec2 first, b2Vec2 second, b2HexColor color, void* context);
    static void drawPoint(b2Vec2 point, float size, b2HexColor color, void* context);

    graphics2d::Renderer2D& renderer;
    graphics2d::DrawOrder order;
    float scale;
    float lineWidth = kLineWidth;
};

} // namespace haylen::physics2d
