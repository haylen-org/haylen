#include "haylen/3d/animation/Pose3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace haylen::animation3d {

Pose3D::Pose3D(std::shared_ptr<const Skeleton3D> posed) : skeleton(std::move(posed)) {
    if (!skeleton) {
        throw std::invalid_argument("A pose needs the skeleton it poses.");
    }

    local.resize(skeleton->getBoneCount());
    model.resize(skeleton->getBoneCount());
    setRest();
    computeModelMatrices();
}

void Pose3D::writeTransforms(std::span<const float> values) {
    if (values.size() < local.size() * kTransformFloats) {
        throw std::invalid_argument("A pose takes ten floats for each bone of its skeleton.");
    }

    const std::span<const float> used = values.first(local.size() * kTransformFloats);
    if (!std::ranges::all_of(used, [](float value) { return std::isfinite(value); })) {
        throw std::invalid_argument("The transforms of a pose hold a value that is not finite.");
    }

    for (std::size_t bone = 0; bone < local.size(); ++bone) {
        const std::span<const float> floats = used.subspan(bone * kTransformFloats, kTransformFloats);
        static_cast<void>(math::Quat{floats[3], floats[4], floats[5], floats[6]}.getNormalized());
    }

    for (std::size_t bone = 0; bone < local.size(); ++bone) {
        const std::span<const float> floats = used.subspan(bone * kTransformFloats, kTransformFloats);
        math::Transform3D& transform = local[bone];
        transform.position = {floats[0], floats[1], floats[2]};
        transform.rotation = math::Quat{floats[3], floats[4], floats[5], floats[6]}.getNormalized();
        transform.scale = {floats[7], floats[8], floats[9]};
    }
}

void Pose3D::readTransforms(std::span<float> values) const {
    if (values.size() < local.size() * kTransformFloats) {
        throw std::invalid_argument("A pose takes ten floats for each bone of its skeleton.");
    }

    for (std::size_t bone = 0; bone < local.size(); ++bone) {
        const math::Transform3D& transform = local[bone];
        const std::span<float> floats = values.subspan(bone * kTransformFloats, kTransformFloats);
        floats[0] = transform.position.x;
        floats[1] = transform.position.y;
        floats[2] = transform.position.z;
        floats[3] = transform.rotation.x;
        floats[4] = transform.rotation.y;
        floats[5] = transform.rotation.z;
        floats[6] = transform.rotation.w;
        floats[7] = transform.scale.x;
        floats[8] = transform.scale.y;
        floats[9] = transform.scale.z;
    }
}

void Pose3D::setRest() noexcept {
    const std::span<const Skeleton3D::Bone> bones = skeleton->getBones();
    for (std::size_t bone = 0; bone < bones.size(); ++bone) {
        local[bone] = bones[bone].rest;
    }
}

void Pose3D::computeModelMatrices() {
    skeleton->computeModelMatrices(local, model);
}

} // namespace haylen::animation3d
