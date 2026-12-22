#pragma once

#include <cstddef>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::physics3d {

class Ragdoll3D;

// The skeleton modifier of a ragdoll, which `Ragdoll3D::getModifier` hands out: it joins the ragdoll to an animator of its skeleton, so the ragdoll follows the pose before the modifier and the animator shows where its bodies are. A kinematic ragdoll moves its parts to that pose over the seconds of each update and leaves the pose as it is, and a dynamic one takes it as the target of its motors and writes the bones with parts as its bodies stand in the world, which the weight of the modifier mixes with the animation. The first update after `bind` or `reset` places the parts at the pose at rest instead. Once its ragdoll is destroyed, the modifier leaves the pose as it is.
class RagdollModifier3D final : public animation3d::SkeletonModifier3D {
  public:
    explicit RagdollModifier3D(Ragdoll3D& owner) noexcept;

    // Throws `std::invalid_argument` for a skeleton other than the one of the ragdoll.
    void bind(const animation3d::Skeleton3D& skeleton) override;
    void apply(animation3d::ModifierPose3D& pose) override;

    // A dynamic ragdoll moves the pose while its bodies are awake.
    [[nodiscard]] bool isMoving() const override;
    void reset() override;

    // Leaves the ragdoll, which its destruction calls, so the modifier moves nothing afterward.
    void detach() noexcept;

  private:
    Ragdoll3D* ragdoll = nullptr;
    std::vector<math::Transform3D> locals;
    bool placing = true;
};

} // namespace haylen::physics3d
