#include "3d/physics/LentShape3D.hpp"

#include "3d/physics/ContractTypes3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::physics3d {

Shape3DClient LentShape3D::lend(std::shared_ptr<const CollisionShape3D> shape) {
    if (!shape) {
        return Shape3DClient();
    }

    auto* lent = new LentShape3D(std::move(shape));
    return lent->getClient();
}

std::shared_ptr<const CollisionShape3D> LentShape3D::find(Shape3DClient shape) {
    if (!shape.isPresent()) {
        return nullptr;
    }

    const auto* lent = dynamic_cast<const LentShape3D*>(Shape3DProvider::findProvider(shape.getObject()));
    if (lent == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The shape was made by a backend of a plugin, and a backend of the engine takes only the shapes that it made.");
    }

    return lent->shape;
}

Shape3DClient::Facts LentShape3D::getFacts() noexcept {
    return {.bounds = shape->getBounds(), .centerOfMass = shape->getCenterOfMass(), .volume = shape->getVolume(), .mass = shape->getMass(), .solid = shape->isSolid()};
}

// The corners of a shape are read whole, as the shape gives them.
void LentShape3D::readTriangles(HaylenSink corners) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [this, corners] {
        for (const math::Vec3 corner : shape->getTriangles()) {
            ContractTypes3D::write(corners, Shape3DClient::Corner{.point = corner});
        }
    });
    // clang-format on
}

void LentShape3D::release() noexcept {
    delete this;
}

} // namespace haylen::physics3d
