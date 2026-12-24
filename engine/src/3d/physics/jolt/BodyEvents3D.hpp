#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>

#include "haylen/3d/physics/Body3D.hpp"

namespace haylen::physics3d::jolt {

// The switches of the events of a body, which the contacts and the activations read on the threads of the step with the body or its user data alone, so they live in bits of the user data of the body above the combine rules of `Materials3D`.
class BodyEvents3D final {
  public:
    [[nodiscard]] static Body3D::Events get(JPH::uint64 userData) noexcept;
    static void set(JPH::Body& body, const Body3D::Events& value) noexcept;

  private:
    static constexpr JPH::uint64 kShift = 8;
    static constexpr JPH::uint64 kContact = JPH::uint64{1} << kShift;
    static constexpr JPH::uint64 kPersist = kContact << 1;
    static constexpr JPH::uint64 kHit = kContact << 2;
    static constexpr JPH::uint64 kSensor = kContact << 3;
    static constexpr JPH::uint64 kSleep = kContact << 4;
    static constexpr JPH::uint64 kMask = kContact | kPersist | kHit | kSensor | kSleep;
};

} // namespace haylen::physics3d::jolt
