#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/PhysicsStepListener.h>

#include <cstdint>
#include <vector>

namespace haylen::physics3d::jolt {

// The velocities of the bodies as each collision step begins, before it adds gravity and forces, which the contacts of that step measure their closing speed with. Jolt calls it at the start of every collision step on one thread of the step, and the contacts read it later in the same collision step. A body that was not active as the step began reads at rest.
class StartVelocities3D final : public JPH::PhysicsStepListener {
  public:
    explicit StartVelocities3D(JPH::uint maxBodies);

    void OnStep(const JPH::PhysicsStepListenerContext& context) override;

    // The velocity of the point of the body as the collision step began.
    [[nodiscard]] JPH::Vec3 getPointVelocity(const JPH::Body& body, JPH::RVec3Arg point) const noexcept;

  private:
    // The velocities of one body and the collision step that copied them.
    struct Entry {
        JPH::Float3 linear{};
        JPH::Float3 angular{};
        std::uint64_t step = 0;
    };

    std::vector<Entry> entries;
    std::uint64_t step = 0;
};

} // namespace haylen::physics3d::jolt
