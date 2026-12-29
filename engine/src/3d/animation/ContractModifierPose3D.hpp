#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/ModifierPose3DClient.hpp"
#include "haylen/3d/animation/ModifierPose3DProvider.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"

namespace haylen::animation3d {

// The pose of an update lent to a modifier of a plugin for one call through `haylen.animation3d.ModifierPose3D`. The modifier keeps the names of the categories that its rays ask for, so casting them again allocates nothing.
class ContractModifierPose3D final : public ModifierPose3DProvider {
  public:
    ContractModifierPose3D(ModifierPose3D& lent, const SkeletonModifier3D::Target& modifierTarget, std::vector<std::string>& keptNames) noexcept : pose(lent), target(modifierTarget), names(keptNames) {}

    [[nodiscard]] float getDeltaSeconds() noexcept override;
    [[nodiscard]] Skeleton3DClient::Transform getWorld() noexcept override;
    [[nodiscard]] Skeleton3DClient::Transform getTransform(std::uint64_t bone) override;
    void setTransform(std::uint64_t bone, const Skeleton3DClient::Transform& transform) override;
    [[nodiscard]] Skeleton3DClient::Transform getModelTransform(std::uint64_t bone) override;
    void setModelTransform(std::uint64_t bone, const Skeleton3DClient::Transform& transform) override;
    void rotateModel(std::uint64_t bone, math::Quat rotation) override;
    [[nodiscard]] math::Vec3 getBoneAxis(std::uint64_t bone) override;
    [[nodiscard]] Skeleton3DClient::Transform getTarget() noexcept override;
    [[nodiscard]] Skeleton3DClient::Transform toSkeleton(const Skeleton3DClient::Transform& transform) noexcept override;
    [[nodiscard]] ModifierPose3DClient::GroundHit castGround(const ModifierPose3DClient::Ray& ray, std::span<const HaylenString> categories) override;
    [[nodiscard]] xr::TrackingClient::Hand readHand(xr::SessionClient::Handedness handedness, HaylenSink joints) override;
    void readBody(HaylenSink joints) override;
    [[nodiscard]] ModifierPose3DClient::TrackedFace readFace() override;

  private:
    [[nodiscard]] std::size_t find(std::uint64_t bone) const;

    ModifierPose3D& pose;
    const SkeletonModifier3D::Target& target;
    std::vector<std::string>& names;
};

} // namespace haylen::animation3d
