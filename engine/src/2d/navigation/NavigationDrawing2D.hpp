#pragma once

#include <span>

#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// The shapes and colors of the `navigation2d` debug drawing, which draw as lines in the units of the world through a debug drawing of a canvas of 2D without allocating, with widths in points of the screen.
class NavigationDrawing2D final {
  public:
    static constexpr float kThin = 1.0F;
    static constexpr float kRegular = 2.0F;
    static constexpr float kThick = 3.0F;

    static constexpr math::Color kEdge = math::Color::fromRgba8(90, 160, 255, 140);
    static constexpr math::Color kWall = math::Color::fromRgba8(240, 240, 240);
    static constexpr math::Color kTileEdge = math::Color::fromRgba8(70, 150, 255);
    static constexpr math::Color kLink = math::Color::fromRgba8(255, 170, 40);
    static constexpr math::Color kObstacle = math::Color::fromRgba8(255, 80, 70);
    static constexpr math::Color kWalking = math::Color::fromRgba8(60, 220, 160);
    static constexpr math::Color kOnLink = math::Color::fromRgba8(255, 170, 40);
    static constexpr math::Color kInvalid = math::Color::fromRgba8(255, 60, 60);
    static constexpr math::Color kPath = math::Color::fromRgba8(255, 230, 90);
    static constexpr math::Color kVelocity = math::Color::fromRgba8(120, 255, 120);

    static void drawLine(const debug::DebugDrawClient& target, math::Vec2 from, math::Vec2 to, float thickness, math::Color color) noexcept;
    static void drawOutline(const debug::DebugDrawClient& target, std::span<const math::Vec2> points, float thickness, math::Color color) noexcept;
    static void drawRing(const debug::DebugDrawClient& target, math::Vec2 center, float radius, float thickness, math::Color color) noexcept;

    // A line from one point to the other with a head at its end that points along it.
    static void drawArrow(const debug::DebugDrawClient& target, math::Vec2 from, math::Vec2 to, float thickness, math::Color color) noexcept;

  private:
    // The head of an arrow is this many times its width long.
    static constexpr float kHead = 6.0F;
};

} // namespace haylen::navigation2d
