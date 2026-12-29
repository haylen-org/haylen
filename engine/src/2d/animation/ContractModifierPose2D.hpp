#pragma once

#include <cstdint>

#include "haylen/2d/animation/ModifierPose2D.hpp"
#include "haylen/2d/animation/ModifierPose2DProvider.hpp"
#include "haylen/2d/animation/Skeleton2DClient.hpp"
#include "haylen/2d/animation/SkeletonModifier2D.hpp"

namespace haylen::animation2d {

// The pose of an update lent to a modifier of a plugin for one call through `haylen.animation2d.ModifierPose2D`.
class ContractModifierPose2D final : public ModifierPose2DProvider {
  public:
    ContractModifierPose2D(ModifierPose2D& lent, const SkeletonModifier2D::Target& modifierTarget) noexcept : pose(lent), target(modifierTarget) {}

    [[nodiscard]] float getDeltaSeconds() noexcept override;
    [[nodiscard]] Skeleton2DClient::Transform getWorld() noexcept override;
    [[nodiscard]] Skeleton2DClient::Transform getTransform(std::uint64_t bone) override;
    void setTransform(std::uint64_t bone, const Skeleton2DClient::Transform& transform) override;
    [[nodiscard]] Skeleton2DClient::Transform getModelTransform(std::uint64_t bone) override;
    void setModelTransform(std::uint64_t bone, const Skeleton2DClient::Transform& transform) override;
    void rotateModel(std::uint64_t bone, float radians) override;
    [[nodiscard]] Skeleton2DClient::Transform getTarget() noexcept override;
    [[nodiscard]] Skeleton2DClient::Transform toSkeleton(const Skeleton2DClient::Transform& transform) override;

  private:
    [[nodiscard]] std::size_t find(std::uint64_t bone) const;

    ModifierPose2D& pose;
    const SkeletonModifier2D::Target& target;
};

} // namespace haylen::animation2d
