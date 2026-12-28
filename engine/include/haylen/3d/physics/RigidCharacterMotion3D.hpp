#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CharacterFit3D.hpp"
#include "haylen/3d/physics/CharacterGround3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/RigidCharacter3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The motion of a rigid character, which the simulation of a backend makes for `RigidCharacter3D`: a dynamic body that the solver moves, and the ground under it. The character checks every value before it reaches the motion and calls it on the thread that steps the world, between steps, so a motion trusts its input.
class RigidCharacterMotion3D {
  public:
    RigidCharacterMotion3D() = default;
    virtual ~RigidCharacterMotion3D() = default;

    RigidCharacterMotion3D(const RigidCharacterMotion3D&) = delete;
    RigidCharacterMotion3D& operator=(const RigidCharacterMotion3D&) = delete;

    // Finds the ground under the body where the last step left it.
    virtual void findGround() = 0;

    [[nodiscard]] virtual math::Vec3 getVelocity() const = 0;
    virtual void setVelocity(math::Vec3 value) = 0;
    [[nodiscard]] virtual Body3D::Transform getTransform() const = 0;
    virtual void setTransform(const Body3D::Transform& value) = 0;
    [[nodiscard]] virtual CharacterGround3D::Found getGround() const = 0;

    // Switches to a solid shape of the backend unless it overlaps the geometry around the character and the fit checks it, and tells whether it switched. A shape that the character has already changes nothing.
    [[nodiscard]] virtual bool setShape(const std::shared_ptr<const CollisionShape3D>& value, CharacterFit3D fit) = 0;

    // Takes the up direction and the slope.
    virtual void configure(const RigidCharacter3D::Options& value) = 0;

    // The body of the character, or nothing when the simulation holds no room for it.
    [[nodiscard]] virtual std::optional<std::uint64_t> getBodyId() const = 0;
};

} // namespace haylen::physics3d
