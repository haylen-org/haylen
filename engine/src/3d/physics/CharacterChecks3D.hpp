#pragma once

#include <memory>

#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// The checks that the virtual and the rigid characters share, which throw `std::invalid_argument` with a sentence that names the option.
class CharacterChecks3D final {
  public:
    static void checkUp(math::Vec3 up);
    static void checkSlope(float maxSlopeAngle);

    // A character needs a solid shape of the backend of its world.
    static void checkShape(const PhysicsWorld3D& world, const std::shared_ptr<const CollisionShape3D>& shape);
};

} // namespace haylen::physics3d
