#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/BodyFilter.h>

#include <span>

#include "haylen/3d/physics/Simulation3D.hpp"

namespace haylen::physics3d::jolt {

// The bodies that a query skips, in the list that its filter names, which a query reads on any thread without a copy.
class IgnoredBodies3D final : public JPH::BodyFilter {
  public:
    explicit IgnoredBodies3D(std::span<const Simulation3D::BodyId> bodies) noexcept : ignored(bodies) {}

    [[nodiscard]] bool ShouldCollide(const JPH::BodyID& body) const override;

  private:
    std::span<const Simulation3D::BodyId> ignored;
};

} // namespace haylen::physics3d::jolt
