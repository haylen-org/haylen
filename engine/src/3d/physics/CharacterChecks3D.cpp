#include "3d/physics/CharacterChecks3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics3d {

void CharacterChecks3D::checkUp(math::Vec3 up) {
    const float length = up.getLength();
    if (!std::isfinite(length) || std::abs(length - 1.0F) > 1.0e-3F) {
        throw std::invalid_argument("The \"up\" direction of a 3D character must be a vector of length one.");
    }
}

void CharacterChecks3D::checkSlope(float maxSlopeAngle) {
    if (!std::isfinite(maxSlopeAngle) || maxSlopeAngle < 0.0F || maxSlopeAngle > math::Math::kPi * 0.5F) {
        throw std::invalid_argument("The \"maxSlopeAngle\" of a 3D character must be an angle from 0 to a quarter turn, in radians.");
    }
}

void CharacterChecks3D::checkShape(const PhysicsWorld3D& world, const std::shared_ptr<const CollisionShape3D>& shape) {
    if (shape == nullptr) {
        throw std::invalid_argument("A 3D character needs a shape, such as a capsule.");
    }

    if (shape->getBackendName() != world.getBackendName()) {
        throw std::invalid_argument(std::format("The shape of a 3D character was made by the 3D physics backend \"{}\", and the world takes only shapes of its own backend \"{}\".", shape->getBackendName(), world.getBackendName()));
    }

    if (!shape->isSolid()) {
        throw std::invalid_argument(std::format("A 3D character needs a shape with a volume, and a {} has none. Give it a capsule or a compound of convex shapes.", core::EnumNames<CollisionShape3D::Kind>::name(shape->getKind())));
    }
}

} // namespace haylen::physics3d
