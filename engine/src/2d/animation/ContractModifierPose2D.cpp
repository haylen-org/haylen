#include "2d/animation/ContractModifierPose2D.hpp"

#include "2d/animation/ContractSkeleton2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"

namespace haylen::animation2d {

std::size_t ContractModifierPose2D::find(std::uint64_t bone) const {
    return ContractSkeleton2D::find(pose.getSkeleton(), bone);
}

float ContractModifierPose2D::getDeltaSeconds() noexcept {
    return pose.getDeltaSeconds();
}

Skeleton2DClient::Transform ContractModifierPose2D::getWorld() noexcept {
    return ContractSkeleton2D::toContract(nodes2d::NodePlacement2D::of(pose.getWorld()));
}

Skeleton2DClient::Transform ContractModifierPose2D::getLocal(std::uint64_t bone) {
    return ContractSkeleton2D::toContract(pose.getLocal(find(bone)));
}

void ContractModifierPose2D::setLocal(std::uint64_t bone, const Skeleton2DClient::Transform& transform) {
    pose.setLocal(find(bone), ContractSkeleton2D::fromContract(transform));
}

Skeleton2DClient::Transform ContractModifierPose2D::getModel(std::uint64_t bone) {
    return ContractSkeleton2D::toContract(pose.getModel(find(bone)));
}

void ContractModifierPose2D::setModel(std::uint64_t bone, const Skeleton2DClient::Transform& transform) {
    pose.setModel(find(bone), ContractSkeleton2D::fromContract(transform));
}

void ContractModifierPose2D::rotateModel(std::uint64_t bone, float radians) {
    pose.rotateModel(find(bone), radians);
}

Skeleton2DClient::Transform ContractModifierPose2D::getTarget() noexcept {
    return ContractSkeleton2D::toContract(pose.resolve(target));
}

Skeleton2DClient::Transform ContractModifierPose2D::toSkeleton(const Skeleton2DClient::Transform& transform) {
    return ContractSkeleton2D::toContract(pose.resolve({.node = {}, .transform = ContractSkeleton2D::fromContract(transform)}));
}

} // namespace haylen::animation2d
