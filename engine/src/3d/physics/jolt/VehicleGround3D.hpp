#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>

#include <cstddef>
#include <vector>

namespace haylen::physics3d::jolt {

// Wakes a sleeping vehicle whose ground went or moved, since its chassis hangs on its wheels and touches nothing by itself. The state of a world holds the length of every suspension, so a restored step wakes the vehicle where the first one did.
class VehicleGround3D final {
  public:
    explicit VehicleGround3D(std::size_t wheelCount) : lengths(wheelCount) {}

    // Reads the suspensions as the last collision step left them, before the wheels look for the ground again.
    void read(const JPH::VehicleConstraint& vehicle);
    void check(const JPH::VehicleConstraint& vehicle, JPH::PhysicsSystem& system) const;

  private:
    std::vector<float> lengths;
};

} // namespace haylen::physics3d::jolt
