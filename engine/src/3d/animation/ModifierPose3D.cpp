#include "haylen/3d/animation/ModifierPose3D.hpp"

#include <format>
#include <stdexcept>

#include "haylen/3d/animation/Skeleton3D.hpp"

namespace haylen::animation3d {

ModifierPose3D::ModifierPose3D(Pose3D& moved, std::span<math::Transform3D> modelRoom, const math::Transform3D& skeletonWorld, float seconds) : ModifierPose3D(moved, modelRoom, skeletonWorld, seconds, Surroundings{}) {}

ModifierPose3D::ModifierPose3D(Pose3D& moved, std::span<math::Transform3D> modelRoom, const math::Transform3D& skeletonWorld, float seconds, Surroundings around) : pose(moved), model(modelRoom), world(skeletonWorld), deltaSeconds(seconds), surroundings(around) {
    if (model.size() != pose.getSkeleton().getBoneCount()) {
        throw std::invalid_argument("The pose of a skeleton modifier needs room for the model transform of every bone.");
    }
}

std::optional<std::size_t> ModifierPose3D::findBone(std::string_view name) const noexcept {
    return pose.getSkeleton().findBone(name);
}

const math::Transform3D& ModifierPose3D::getTransform(std::size_t bone) const {
    requireBone(bone);
    return pose.getLocalTransforms()[bone];
}

void ModifierPose3D::setTransform(std::size_t bone, const math::Transform3D& value) {
    requireBone(bone);
    pose.getLocalTransforms()[bone] = value;
    clean = std::min(clean, bone);
}

// The parents come before their bones, so the transforms from the first stale bone up to this one depend only on transforms already worked out.
const math::Transform3D& ModifierPose3D::getModelTransform(std::size_t bone) {
    requireBone(bone);
    const std::span<const Skeleton3D::Bone> bones = pose.getSkeleton().getBones();
    const std::span<const math::Transform3D> local = pose.getLocalTransforms();
    for (; clean <= bone; ++clean) {
        const std::optional<std::size_t> parent = bones[clean].parent;
        model[clean] = parent ? model[*parent] * local[clean] : local[clean];
    }

    return model[bone];
}

void ModifierPose3D::setModelTransform(std::size_t bone, const math::Transform3D& value) {
    requireBone(bone);
    const std::optional<std::size_t> parent = pose.getSkeleton().getBones()[bone].parent;
    if (parent) {
        const math::Vec3 above = getModelTransform(*parent).scale;
        if (above.x == 0.0F || above.y == 0.0F || above.z == 0.0F) {
            return;
        }
    }

    const math::Transform3D local = parent ? toLocal(getModelTransform(*parent), value) : value;
    setTransform(bone, math::Transform3D{.position = local.position, .rotation = local.rotation.getNormalized(), .scale = local.scale});
}

// The turn applies in the space of the skeleton, so under a parent it becomes the parent's inverse turn, the turn and the parent's turn around the local rotation.
void ModifierPose3D::rotateModel(std::size_t bone, const math::Quat& rotation) {
    requireBone(bone);
    const std::optional<std::size_t> parent = pose.getSkeleton().getBones()[bone].parent;
    math::Transform3D local = getTransform(bone);
    if (parent) {
        const math::Transform3D above = getModelTransform(*parent);
        local.rotation = (above.applyInverseRotation(rotation * above.rotation) * local.rotation).getNormalized();
    } else {
        local.rotation = (rotation * local.rotation).getNormalized();
    }

    setTransform(bone, local);
}

math::Transform3D ModifierPose3D::resolve(const SkeletonModifier3D::Target& target) const {
    const nodes3d::Node3D& node = target.node;
    const math::Transform3D placed = node.isValid() ? math::Transform3D{node.getWorldPosition(), node.getWorldRotation(), node.getWorldScale()} : target.transform;
    return toLocal(world, placed);
}

math::Transform3D ModifierPose3D::toLocal(const math::Transform3D& holder, const math::Transform3D& placed) {
    return {holder.applyInverse(placed.position), holder.applyInverseRotation(placed.rotation).getNormalized(), placed.scale / holder.scale};
}

std::optional<Ground3D::Hit> ModifierPose3D::castGround(const math::Ray3D& ray, std::span<const std::string> categories) const {
    if (surroundings.ground == nullptr || surroundings.tree == nullptr) {
        return std::nullopt;
    }

    return surroundings.ground->cast(*surroundings.tree, ray, categories);
}

const xr::Hand* ModifierPose3D::findHand(xr::SessionClient::Handedness side) const noexcept {
    for (const xr::Hand& hand : surroundings.hands) {
        if (hand.handedness == side && hand.tracked) {
            return &hand;
        }
    }

    return nullptr;
}

const xr::Body* ModifierPose3D::findBody() const noexcept {
    return surroundings.body != nullptr && surroundings.body->tracked ? surroundings.body : nullptr;
}

const xr::Face* ModifierPose3D::findFace() const noexcept {
    return surroundings.face != nullptr && surroundings.face->tracked ? surroundings.face : nullptr;
}

math::Vec3 ModifierPose3D::getBoneAxis(std::size_t bone) const {
    requireBone(bone);
    const std::span<const Skeleton3D::Bone> bones = pose.getSkeleton().getBones();
    for (std::size_t child = bone + 1; child < bones.size(); ++child) {
        if (bones[child].parent == bone && !bones[child].rest.position.isZero()) {
            return bones[child].rest.position.getNormalized();
        }
    }

    return math::Vec3::up();
}

void ModifierPose3D::requireBone(std::size_t bone) const {
    if (bone >= pose.getSkeleton().getBoneCount()) {
        throw std::out_of_range(std::format("The skeleton has {} bones, so it has no bone {}.", pose.getSkeleton().getBoneCount(), bone));
    }
}

} // namespace haylen::animation3d
