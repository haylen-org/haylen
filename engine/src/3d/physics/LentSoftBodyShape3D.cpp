#include "3d/physics/LentSoftBodyShape3D.hpp"

#include "haylen/core/ContractError.hpp"

namespace haylen::physics3d {

SoftBodyShape3DClient LentSoftBodyShape3D::lend(std::shared_ptr<const SoftBodyShape3D> shape) {
    auto* lent = new LentSoftBodyShape3D(std::move(shape));
    return lent->getClient();
}

std::shared_ptr<const SoftBodyShape3D> LentSoftBodyShape3D::find(SoftBodyShape3DClient shape) {
    const auto* lent = dynamic_cast<const LentSoftBodyShape3D*>(SoftBodyShape3DProvider::findProvider(shape.getObject()));
    if (lent == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The template of soft bodies was made by a backend of a plugin, and a backend of the engine takes only the templates that it made.");
    }

    return lent->shape;
}

void LentSoftBodyShape3D::release() noexcept {
    delete this;
}

} // namespace haylen::physics3d
