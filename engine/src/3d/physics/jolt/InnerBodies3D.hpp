#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyFilter.h>

namespace haylen::physics3d::jolt {

// The inner bodies of the virtual characters of a world, which a virtual character meets through the collision of characters and never as bodies, so the queries of a virtual character skip them. A mark in the user data of the body tells them apart, which the threads of a step read with the body alone.
class InnerBodies3D final : public JPH::BodyFilter {
  public:
    static void mark(JPH::Body& body) noexcept;

    [[nodiscard]] bool ShouldCollideLocked(const JPH::Body& body) const override;

  private:
    static constexpr JPH::uint64 kMark = JPH::uint64{1} << 16;
};

} // namespace haylen::physics3d::jolt
