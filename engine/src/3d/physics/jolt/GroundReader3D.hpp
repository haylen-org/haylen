#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Character/CharacterBase.h>

#include "haylen/3d/physics/CharacterGround3D.hpp"

namespace haylen::physics3d::jolt {

// Reads the ground of a character of Jolt, virtual or rigid, which both keep it the same way.
class GroundReader3D final {
  public:
    [[nodiscard]] static CharacterGround3D::Found read(const JPH::CharacterBase& character);
};

} // namespace haylen::physics3d::jolt
