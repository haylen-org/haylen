#pragma once

#include <cstddef>
#include <cstdint>

#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// The shapes and colors of the `navigation3d` debug drawing, which draw as lines in meters through a debug drawing of a view of 3D without allocating.
class NavigationDrawing3D final {
  public:
    // Lines lie this far above the surface they mark, so the surface never hides them.
    static constexpr float kLift = 0.04F;

    static constexpr float kThin = 1.0F;
    static constexpr float kRegular = 2.0F;
    static constexpr float kThick = 3.0F;

    static constexpr math::Color kWall = math::Color::fromRgba8(240, 240, 240);
    static constexpr math::Color kTileEdge = math::Color::fromRgba8(70, 150, 255);
    static constexpr math::Color kLink = math::Color::fromRgba8(255, 170, 40);
    static constexpr math::Color kObstacle = math::Color::fromRgba8(255, 80, 70);
    static constexpr math::Color kWalking = math::Color::fromRgba8(60, 220, 160);
    static constexpr math::Color kOnLink = math::Color::fromRgba8(255, 170, 40);
    static constexpr math::Color kInvalid = math::Color::fromRgba8(255, 60, 60);
    static constexpr math::Color kPath = math::Color::fromRgba8(255, 230, 90);
    static constexpr math::Color kVelocity = math::Color::fromRgba8(120, 255, 120);
    static constexpr math::Color kBounds = math::Color::fromRgba8(70, 150, 255);
    // Labels draw in this color and size in points of the screen, with at most this many bytes of text.
    static constexpr math::Color kLabel = math::Color::fromRgba8(240, 240, 240);
    static constexpr float kLabelSize = 13.0F;
    static constexpr std::size_t kLabelLength = 64;

    // The color of the inner edges of the polygons of an area, one hue for each area that repeats every eight areas, with the default area in a soft blue.
    [[nodiscard]] static math::Color getAreaColor(std::uint8_t area) noexcept;

    // A circle that lies flat on the ground around its center.
    static void drawGroundCircle(const debug::DebugDrawClient& target, math::Vec3 center, float radius, float thickness, math::Color color) noexcept;

    // A cylinder that stands on its base, with a circle at each end and four sides.
    static void drawCylinder(const debug::DebugDrawClient& target, math::Vec3 base, float radius, float height, float thickness, math::Color color) noexcept;

    // The twelve edges of a box around its center, turned by the yaw in radians around the up axis.
    static void drawBox(const debug::DebugDrawClient& target, math::Vec3 center, math::Vec3 halfExtents, float yaw, float thickness, math::Color color) noexcept;

    // A curve from one point to the other that rises the height above the straight line between them at its middle, with a head at its end that points along it.
    static void drawArc(const debug::DebugDrawClient& target, math::Vec3 from, math::Vec3 to, float height, bool head, float thickness, math::Color color) noexcept;

  private:
    static constexpr std::size_t kCirclePoints = 25;
    static constexpr std::size_t kArcPoints = 13;
    static constexpr float kHead = 0.3F;
};

} // namespace haylen::navigation3d
