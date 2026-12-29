#include "haylen/2d/animation/ModifierPose2D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/2d/animation/Skeleton2D.hpp"

namespace haylen::animation2d {

ModifierPose2D::ModifierPose2D(Pose2D& moved, const math::Transform2D& skeletonWorld, float seconds) : pose(moved), world(skeletonWorld), toSkeleton(skeletonWorld.getInverse()), deltaSeconds(seconds) {}

std::optional<std::size_t> ModifierPose2D::findBone(std::string_view name) const noexcept {
    return pose.findBone(name);
}

nodes2d::NodePlacement2D ModifierPose2D::getTransform(std::size_t bone) const {
    requireBone(bone);
    const Pose2D::BonePose& local = pose.getBonePoses()[bone];
    return {.position = local.position, .rotation = local.rotation, .scale = local.scale};
}

void ModifierPose2D::setTransform(std::size_t bone, const nodes2d::NodePlacement2D& value) {
    requireBone(bone);
    pose.getBonePoses()[bone] = {.position = value.position, .rotation = value.rotation, .scale = value.scale};
    clean = std::min(clean, bone);
}

nodes2d::NodePlacement2D ModifierPose2D::getModelTransform(std::size_t bone) {
    requireBone(bone);
    return nodes2d::NodePlacement2D::of(compose(bone));
}

void ModifierPose2D::setModelTransform(std::size_t bone, const nodes2d::NodePlacement2D& value) {
    requireBone(bone);
    place(bone, math::Transform2D::compose(value.position, value.rotation, value.scale));
}

void ModifierPose2D::rotateModel(std::size_t bone, float radians) {
    requireBone(bone);
    math::Transform2D turned = compose(bone);
    const math::Vec2 position = turned.getTranslation();
    turned.tx = 0.0F;
    turned.ty = 0.0F;
    place(bone, math::Transform2D::translation(position) * math::Transform2D::rotation(radians) * turned);
}

nodes2d::NodePlacement2D ModifierPose2D::resolve(const SkeletonModifier2D::Target& target) const {
    const nodes2d::NodePlacement2D& given = target.transform;
    const math::Transform2D placed = target.node.isValid() ? target.node.getWorldTransform() : math::Transform2D::compose(given.position, given.rotation, given.scale);
    return nodes2d::NodePlacement2D::of(toSkeleton * placed);
}

void ModifierPose2D::requireBone(std::size_t bone) const {
    const std::size_t count = pose.getSkeleton().getBones().size();
    if (bone >= count) {
        throw std::out_of_range(std::format("The skeleton has {} bones, so it has no bone {}.", count, bone));
    }
}

// The parents come before their bones, so the transforms from the first stale bone up to this one depend only on transforms already worked out.
const math::Transform2D& ModifierPose2D::compose(std::size_t bone) {
    if (clean <= bone) {
        pose.composeWorldTransforms(clean, bone + 1);
        clean = bone + 1;
    }

    return pose.getBoneWorld(bone);
}

math::Transform2D ModifierPose2D::composeHolder(std::size_t bone) {
    const std::optional<std::size_t> parent = pose.getSkeleton().getBones()[bone].parent;
    return parent ? compose(*parent) : math::Transform2D::compose(pose.position, pose.rotation, pose.scale);
}

void ModifierPose2D::place(std::size_t bone, const math::Transform2D& model) {
    const math::Transform2D holder = composeHolder(bone);
    if (holder.isInvertible()) {
        setTransform(bone, nodes2d::NodePlacement2D::of(holder.getInverse() * model));
    }
}

} // namespace haylen::animation2d
