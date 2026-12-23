#include "haylen/3d/animation/SkeletonModifier3D.hpp"

#include <stdexcept>

namespace haylen::animation3d {

void SkeletonModifier3D::save(std::vector<float>& values) const {
    values.clear();
}

void SkeletonModifier3D::restore(std::span<const float> values) {
    if (!values.empty()) {
        throw std::invalid_argument("The skeleton modifier keeps nothing between updates, so it takes back no saved values.");
    }
}

void SkeletonModifier3D::shiftOrigin(const math::DVec3& offset) {
    target.transform.position = offset.rebase(target.transform.position);
}

void SkeletonModifier3D::setTarget(Target value) {
    if (!value.transform.position.isFinite() || !value.transform.scale.isFinite() || value.transform.rotation.getLengthSquared() == 0.0F) {
        throw std::invalid_argument("The target of a skeleton modifier needs a finite position and scale and a rotation of a length above zero.");
    }

    value.transform.rotation = value.transform.rotation.getNormalized();
    target = std::move(value);
}

} // namespace haylen::animation3d
