#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The motion of a character, which the simulation of a backend makes for `Character3D`. The character checks every value before it reaches the motion and calls it on the thread that steps the world, between steps, so a motion trusts its input.
class CharacterMotion3D {
  public:
    // The ground in the terms of `Character3D::Ground`, with the id of the body of the simulation.
    struct Ground {
        Character3D::GroundState state = Character3D::GroundState::InAir;
        math::Vec3 position{};
        math::Vec3 normal{};
        math::Vec3 velocity{};
        std::optional<std::uint32_t> body{};
    };

    CharacterMotion3D() = default;
    virtual ~CharacterMotion3D() = default;

    CharacterMotion3D(const CharacterMotion3D&) = delete;
    CharacterMotion3D& operator=(const CharacterMotion3D&) = delete;

    // Moves the character for the time with the velocity, walking stairs and sticking to the floor as its options say, pushes the bodies it meets under the gravity, and returns the velocity that the geometry let through.
    [[nodiscard]] virtual math::Vec3 move(math::Vec3 velocity, math::Vec3 gravity, float deltaSeconds) = 0;

    // Reads the velocity of the ground again, which moved since the last move, such as a platform.
    virtual void refreshGround() = 0;

    [[nodiscard]] virtual Body::Transform getTransform() const = 0;
    virtual void setTransform(const Body::Transform& value) = 0;
    [[nodiscard]] virtual Ground getGround() const = 0;

    // Switches to a solid shape of the backend unless it overlaps the geometry around the character, and tells whether it switched.
    [[nodiscard]] virtual bool setShape(const std::shared_ptr<const CollisionShape3D>& value) = 0;

    // Takes every option but the shape, the position and the rotation.
    virtual void configure(const Character3D::Options& value) = 0;

    // The body that moves with the character, which the simulation made when the options asked for one, or nothing when they did not or the simulation holds no room for it.
    [[nodiscard]] virtual std::optional<std::uint32_t> getBodyId() const = 0;
};

} // namespace haylen::physics3d
