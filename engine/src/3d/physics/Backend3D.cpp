#include "haylen/3d/physics/Backend3D.hpp"

namespace haylen::physics3d {

std::shared_ptr<const CollisionShape3D> Backend3D::createShape(const CollisionShape3D::Settings& settings) const {
    settings.validate(getName());
    return buildShape(settings);
}

std::shared_ptr<const SoftBodyShape3D> Backend3D::createSoftBodyShape(const SoftBodyShape3D::Settings& settings) const {
    settings.validate();
    return buildSoftBodyShape(settings);
}

} // namespace haylen::physics3d
