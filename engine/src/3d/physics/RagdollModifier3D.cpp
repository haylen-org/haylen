#include "3d/physics/RagdollModifier3D.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <stdexcept>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/physics/Ragdoll3D.hpp"

namespace haylen::physics3d {

RagdollModifier3D::RagdollModifier3D(Ragdoll3D& owner) noexcept : ragdoll(&owner) {}

void RagdollModifier3D::bind(const animation3d::Skeleton3D& skeleton) {
    if (ragdoll == nullptr) {
        return;
    }

    if (&skeleton != ragdoll->options.skeleton.get()) {
        throw std::invalid_argument("The modifier of a 3D ragdoll joins only an animator of the skeleton of the ragdoll. Give the animator the skeleton of the ragdoll.");
    }

    locals.resize(skeleton.getBoneCount());
    placing = true;
}

void RagdollModifier3D::apply(animation3d::ModifierPose3D& pose) {
    if (ragdoll == nullptr || !ragdoll->isValid()) {
        return;
    }

    const std::span<const math::Transform3D> before = pose.getTransforms();
    const math::Transform3D& origin = pose.getWorld();
    if (placing) {
        ragdoll->placeParts(before, origin);
        placing = false;
    }

    if (ragdoll->kinematic) {
        if (pose.getDeltaSeconds() > 0.0F) {
            ragdoll->moveParts(before, origin, pose.getDeltaSeconds());
        }
        return;
    }

    ragdoll->driveParts(before);
    std::ranges::copy(before, locals.begin());
    ragdoll->readParts(locals, origin);
    for (const Ragdoll3D::Built& built : ragdoll->parts) {
        pose.setTransform(built.bone, locals[built.bone]);
    }
}

bool RagdollModifier3D::isMoving() const {
    if (ragdoll == nullptr || !ragdoll->isValid() || ragdoll->kinematic) {
        return false;
    }

    return std::ranges::any_of(ragdoll->parts, [](const Ragdoll3D::Built& built) { return built.body.isValid() && built.body.isAwake(); });
}

void RagdollModifier3D::reset() {
    placing = true;
}

void RagdollModifier3D::detach() noexcept {
    ragdoll = nullptr;
}

} // namespace haylen::physics3d
