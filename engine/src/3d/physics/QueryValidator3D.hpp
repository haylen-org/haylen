#pragma once

#include <string_view>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// Checks what a query of a 3D world receives before it reaches the backend: finite values within `kMaxCoordinate` meters of the origin, rays with a unit direction and a length of zero or more, rotations of length one and solid shapes of the backend of the world. Each check throws `std::invalid_argument` with a sentence that says what to change.
class QueryValidator3D final {
  public:
    // The farthest a point of a query lies from the origin on each axis, a thousand kilometers, far past any world that the single precision of the simulation keeps steady. A ray may reach past it, even without end, since the world ends it where its bodies end, and a shape moves at most across that whole space.
    static constexpr float kMaxCoordinate = 1.0e6F;
    static constexpr float kMaxMotion = 2.0F * kMaxCoordinate;

    static void checkRay(const math::Ray3D& ray);
    static void checkPoint(std::string_view what, math::Vec3 point);
    static void checkSphere(const math::Sphere3D& sphere);
    static void checkBox(const math::Box3D& box);
    static void checkShape(const CollisionShape3D& shape, std::string_view backend);
    static void checkTransform(const Body3D::Transform& transform);
    static void checkMotion(math::Vec3 motion);

  private:
    // A direction may be off a length of one by this much.
    static constexpr float kDirectionTolerance = 1.0e-3F;
};

} // namespace haylen::physics3d
