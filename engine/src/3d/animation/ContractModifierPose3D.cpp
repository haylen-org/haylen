#include "3d/animation/ContractModifierPose3D.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>

#include "3d/animation/ContractSkeleton3D.hpp"
#include "haylen/3d/animation/SkeletonValues3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation3d {

std::size_t ContractModifierPose3D::find(std::uint64_t bone) const {
    return ContractSkeleton3D::find(pose.getSkeleton(), bone);
}

float ContractModifierPose3D::getDeltaSeconds() noexcept {
    return pose.getDeltaSeconds();
}

Skeleton3DClient::Transform ContractModifierPose3D::getWorld() noexcept {
    return SkeletonValues3D::toContract(pose.getWorld());
}

Skeleton3DClient::Transform ContractModifierPose3D::getTransform(std::uint64_t bone) {
    return SkeletonValues3D::toContract(pose.getTransform(find(bone)));
}

void ContractModifierPose3D::setTransform(std::uint64_t bone, const Skeleton3DClient::Transform& transform) {
    pose.setTransform(find(bone), SkeletonValues3D::fromContract(transform));
}

Skeleton3DClient::Transform ContractModifierPose3D::getModelTransform(std::uint64_t bone) {
    return SkeletonValues3D::toContract(pose.getModelTransform(find(bone)));
}

void ContractModifierPose3D::setModelTransform(std::uint64_t bone, const Skeleton3DClient::Transform& transform) {
    pose.setModelTransform(find(bone), SkeletonValues3D::fromContract(transform));
}

void ContractModifierPose3D::rotateModel(std::uint64_t bone, math::Quat rotation) {
    pose.rotateModel(find(bone), rotation);
}

math::Vec3 ContractModifierPose3D::getBoneAxis(std::uint64_t bone) {
    return pose.getBoneAxis(find(bone));
}

Skeleton3DClient::Transform ContractModifierPose3D::getTarget() noexcept {
    return SkeletonValues3D::toContract(pose.resolve(target));
}

Skeleton3DClient::Transform ContractModifierPose3D::toSkeleton(const Skeleton3DClient::Transform& transform) noexcept {
    return SkeletonValues3D::toContract(pose.resolve({.transform = SkeletonValues3D::fromContract(transform)}));
}

ModifierPose3DClient::GroundHit ContractModifierPose3D::castGround(const ModifierPose3DClient::Ray& ray, std::span<const HaylenString> categories) {
    names.resize(std::max(names.size(), categories.size()));
    for (std::size_t index = 0; index < categories.size(); ++index) {
        names[index] = core::ContractValues::fromC(categories[index]);
    }

    try {
        const std::optional<Ground3D::Hit> hit = pose.castGround({ray.origin, ray.direction, ray.length}, std::span(names).first(categories.size()));
        return hit ? ModifierPose3DClient::GroundHit{.found = true, .point = hit->point, .normal = hit->normal} : ModifierPose3DClient::GroundHit{};
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

xr::TrackingClient::Hand ContractModifierPose3D::readHand(xr::SessionClient::Handedness handedness, HaylenSink joints) {
    const xr::Hand* hand = pose.findHand(handedness);
    if (hand == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "No session of XR tracks the hand.");
    }

    for (const xr::TrackingClient::Joint& joint : hand->joints) {
        const HaylenXrTrackingJoint item = xr::TrackingClient::Joint::toC(joint);
        joints.write(joints.user, &item);
    }

    return {.handedness = hand->handedness, .pinch = hand->pinch, .aim = hand->aim};
}

void ContractModifierPose3D::readBody(HaylenSink joints) {
    const xr::Body* body = pose.findBody();
    if (body == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "No session of XR tracks a body.");
    }

    for (const xr::TrackingClient::BodyJoint& joint : body->joints) {
        const HaylenXrTrackingBodyJoint item = xr::TrackingClient::BodyJoint::toC(joint);
        joints.write(joints.user, &item);
    }
}

ModifierPose3DClient::TrackedFace ContractModifierPose3D::readFace() {
    const xr::Face* face = pose.findFace();
    if (face == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "No session of XR tracks a face.");
    }

    return {.face = {.location = face->location, .upperConfidence = face->upperConfidence, .lowerConfidence = face->lowerConfidence}, .weights = face->weights};
}

} // namespace haylen::animation3d
