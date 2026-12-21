#pragma once

#include <string_view>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// Checks what a query of a 2D world receives before it reaches the simulation, in world units at the scale of the world: finite values within the hundred kilometers around the origin that a world holds, rays with a unit direction and a length of zero or more, and rotations that are finite. Each check throws `std::invalid_argument` with a sentence that says what to change.
class QueryValidator2D final {
  public:
    // The farthest a point of a query lies from the origin on each axis, in meters, where a world keeps its bodies. A ray may reach past it, even without end, since the world ends it there, and a shape moves at most across that whole space.
    static constexpr float kMaxMeters = 1.0e5F;
    static constexpr float kMaxMotionMeters = 2.0F * kMaxMeters;

    static void checkRay(const math::Ray2D& ray, float scale);
    static void checkPoint(std::string_view what, math::Vec2 point, float scale);
    static void checkCircle(const math::Circle2D& circle, float scale);
    static void checkRect(const math::Rect2D& rect, float scale);
    static void checkTransform(const Body2D::Transform& transform, float scale);
    static void checkMotion(math::Vec2 motion, float scale);
    static void checkRadius(float radius, float scale);

  private:
    // A direction may be off a length of one by this much.
    static constexpr float kDirectionTolerance = 1.0e-3F;
};

} // namespace haylen::physics2d
