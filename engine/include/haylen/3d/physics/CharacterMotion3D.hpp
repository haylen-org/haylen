#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/CharacterFit3D.hpp"
#include "haylen/3d/physics/CharacterGround3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The motion of a character, which the simulation of a backend makes for `Character3D`. The character checks every value before it reaches the motion and calls it on the thread that steps the world, between steps, so a motion trusts its input.
class CharacterMotion3D {
  public:
    CharacterMotion3D() = default;
    virtual ~CharacterMotion3D() = default;

    CharacterMotion3D(const CharacterMotion3D&) = delete;
    CharacterMotion3D& operator=(const CharacterMotion3D&) = delete;

    // Moves the character for the time with the velocity, walking stairs and sticking to the floor as its options say, pushes the bodies it meets under the gravity, and returns the velocity that the geometry let through.
    [[nodiscard]] virtual math::Vec3 move(math::Vec3 velocity, math::Vec3 gravity, float deltaSeconds) = 0;

    // Reads the velocity of the ground again, which moved since the last move, such as a platform.
    virtual void refreshGround() = 0;

    [[nodiscard]] virtual Body3D::Transform getTransform() const = 0;
    virtual void setTransform(const Body3D::Transform& value) = 0;
    [[nodiscard]] virtual CharacterGround3D::Found getGround() const = 0;

    // Switches to a solid shape of the backend unless it overlaps the geometry around the character and the fit checks it, and tells whether it switched. A shape that the character has already changes nothing.
    [[nodiscard]] virtual bool setShape(const std::shared_ptr<const CollisionShape3D>& value, CharacterFit3D fit) = 0;

    // Takes every option but the shape, the position and the rotation.
    virtual void configure(const Character3D::Options& value) = 0;

    // The body that moves with the character, which the simulation made when the options asked for one, or nothing when they did not or the simulation holds no room for it.
    [[nodiscard]] virtual std::optional<std::uint64_t> getBodyId() const = 0;
};

} // namespace haylen::physics3d
