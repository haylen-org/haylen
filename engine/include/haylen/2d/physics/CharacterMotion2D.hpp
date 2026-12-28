#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/2d/physics/CharacterGround2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The motion of a character, which the simulation of a backend makes for `Character2D` around the kinematic body that follows it. The character checks every value before it reaches the motion and calls it on the thread that steps the world, between steps and only while its body lives, so a motion trusts its input and holds its simulation.
class CharacterMotion2D {
  public:
    // Where the character stands after a move or a teleport, and what it touches.
    struct State {
        math::Vec2 position{};
        bool grounded = false;
        bool onWall = false;
        bool onCeiling = false;
    };

    // The ground under the feet as `CharacterGround2D` tells it, with the id of the body that the character stands on, or 0 without one.
    struct Ground {
        CharacterGround2D::State state = CharacterGround2D::State::InAir;
        math::Vec2 position{};
        math::Vec2 normal{0.0F, -1.0F};
        math::Vec2 velocity{};
        std::uint64_t body = 0;
    };

    CharacterMotion2D() = default;
    virtual ~CharacterMotion2D() = default;

    CharacterMotion2D(const CharacterMotion2D&) = delete;
    CharacterMotion2D& operator=(const CharacterMotion2D&) = delete;

    // Moves the character by the delta as `Character2D::move` describes, pushes the dynamic bodies it walks into and moves its body after it.
    [[nodiscard]] virtual State move(math::Vec2 delta) = 0;

    // Teleports the character and its body and finds the ground under it.
    [[nodiscard]] virtual State setPosition(math::Vec2 value) = 0;

    // Whether a new shape of a character takes the place of the old one only where it overlaps nothing, or always, as a restored state asks.
    enum class Fit : std::uint8_t {
        Checked,
        Forced,
    };

    // Gives the character and the body that follows it another shape around the same position, keeping the ground and the surfaces of the last move, and returns whether it did. A shape that is already in use changes nothing.
    [[nodiscard]] virtual bool setShape(const std::shared_ptr<const CollisionShape2D>& shape, Fit fit) = 0;

    [[nodiscard]] virtual math::Vec2 clip(math::Vec2 velocity) const = 0;

    // Forgets the ground, as the character starts to drop through the platform it stands on.
    virtual void leaveGround() = 0;

    [[nodiscard]] virtual Ground getGround() const = 0;

    // Takes the slope and the floor distance, which change while the character lives.
    virtual void configure(float maxSlopeAngle, float floorDistance) = 0;

    // Appends what the motion keeps between moves, such as the ground it stands on, to the saved state of the world through `physics::StateBytes`.
    virtual void saveState(std::vector<std::byte>& bytes) const = 0;

    // Takes back what `saveState` appended from the front of the bytes and moves past it, or returns false for bytes that end first.
    [[nodiscard]] virtual bool restoreState(std::span<const std::byte>& bytes) = 0;

    // Mixes what the motion keeps between moves bit for bit into the state hash of the world.
    virtual void hashState(core::Fnv1a<std::uint64_t>& hash) const = 0;
};

} // namespace haylen::physics2d
