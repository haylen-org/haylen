#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CharacterGround2D.hpp"
#include "haylen/2d/physics/CharacterMotion2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/WorldHelper2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class PhysicsWorld2D;

// A kinematic character of a 2D world: an upright capsule or a circle that moves by the displacements an app asks for and slides along what it hits, without the solver pushing it around. It stands still on slopes it can climb, keeps its speed along them, steps onto ledges up to its step height, sticks to the floor over crests and down slopes, rides the bodies it stands on, stops at ceilings and walls, passes one-way platforms from their closed side and pushes dynamic bodies with its strength. The part that collides covers the character above its step height, and a ray under its middle finds the ground, so steps rise under it smoothly, while its round bottom rests on the edge of a platform that its middle passed. A kinematic body of that part follows the character, so other bodies collide with it too. The character owns that body, and the end of its world destroys it.
class Character2D final : public WorldHelper2D, public std::enable_shared_from_this<Character2D> {
  public:
    // The shape is a circle or a capsule whose ends lie on the vertical line through its origin, and the position is where that origin stands, so a capsule that stands above its origin puts the feet of the character at its position. The step height counts from the lowest point of the shape. The slope is the steepest angle in radians it stands on and walks up, and the floor distance how far below its feet it sticks to the floor while it does not move up. The strength, in world units, is the most force it pushes the dynamic bodies it walks into with.
    struct Options {
        std::shared_ptr<const CollisionShape2D> shape{};
        math::Vec2 position{};
        float maxSlopeAngle = 0.87F;
        float stepHeight = 0.0F;
        float floorDistance = 8.0F;
        float strength = 20000.0F;
        CollisionFilter2D filter{};
    };

    static void describe(core::TypeBuilder<Character2D>& type);

    // Returns the shape as the capsule that the queries of a character move, whose first end is the upper one, and a circle as a capsule whose ends meet. Throws `std::invalid_argument` for no shape and for any other one.
    [[nodiscard]] static CollisionShape2D::Capsule readCapsule(const CollisionShape2D* shape);

    // Returns the shape of the body that follows a character, the capsule above the step height.
    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> makeBodyShape(const CollisionShape2D& shape, float stepHeight);

    // Throws `std::invalid_argument` for a shape that is no circle and no upright capsule, a radius of 0.01 meters or less, a shape that leaves less than twice its radius above the step height, a slope that is negative or not below half pi radians, or a negative step height, floor distance or strength.
    Character2D(PhysicsWorld2D& owner, const Options& settings);
    ~Character2D();

    Character2D(const Character2D&) = delete;
    Character2D& operator=(const Character2D&) = delete;

    // Moves by `delta` in world units, sliding along what it hits, and returns how far it went. On walkable ground a downward part of the delta, such as gravity, holds it on the ground instead of sliding it down, and the sideways part follows the ground at its full length. The ground it stands on carries it by the way that it goes in the coming step, so both arrive together once the world stepped.
    math::Vec2 move(math::Vec2 delta);

    // Removes from a velocity what pushes into the ground, walls and ceilings of the last move, which stops a fall on landing and a jump at a ceiling. The speed toward dynamic bodies stays, because the character pushes them. A destroyed character keeps the velocity as it is.
    [[nodiscard]] math::Vec2 clip(math::Vec2 velocity) const;

    // Lets the character pass through every one-way platform for `seconds`, and through a platform it is still inside after that until it leaves it. Throws `std::invalid_argument` for a negative time.
    void dropThrough(float seconds);

    // Teleports the character and its body. Throws `std::logic_error` once the character was destroyed.
    void setPosition(math::Vec2 value);
    [[nodiscard]] math::Vec2 getPosition() const noexcept {
        return position;
    }

    // Switches to another shape around the same position unless the new shape overlaps the geometry around the character, such as standing up under a low ceiling, and tells whether it switched. The velocity, the ground, a drop through a platform and the body stay. Throws as the options do for the shape, and `std::logic_error` once the character was destroyed.
    bool switchShape(std::shared_ptr<const CollisionShape2D> value);
    [[nodiscard]] const std::shared_ptr<const CollisionShape2D>& getShape() const noexcept {
        return options.shape;
    }

    // The ground under the feet, whose velocity a jump from a moving platform keeps. A destroyed character stands in the air.
    [[nodiscard]] CharacterGround2D getGround() const;
    [[nodiscard]] bool isOnGround() const noexcept {
        return grounded;
    }
    [[nodiscard]] bool isOnWall() const noexcept {
        return onWall;
    }
    [[nodiscard]] bool isOnCeiling() const noexcept {
        return onCeiling;
    }

    [[nodiscard]] Body2D getBody() const noexcept {
        return body;
    }
    [[nodiscard]] bool isValid() const noexcept {
        return body.isValid();
    }

    // The lifetime of the character, which ends as it is destroyed, for what follows it without owning it.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

    // The world of the character, which an ended character may have outlived.
    [[nodiscard]] PhysicsWorld2D& getWorld() const noexcept {
        return world;
    }

    // Destroys the body that follows the character, after which the character no longer moves.
    void destroy();

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    void setMaxSlopeAngle(float value);
    void setFloorDistance(float value);

    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte>& bytes) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    static constexpr std::string_view kStateKind = "character2d";

    // The shape of a character has a radius of more than this many meters.
    static constexpr float kMinRadiusMeters = 0.01F;

    void checkShape(const CollisionShape2D* value) const;

    // Returns the motion of a live character after the rays of every batch ended. Throws `std::logic_error` once the character was destroyed.
    [[nodiscard]] CharacterMotion2D& changeMotion();
    void applyState(const CharacterMotion2D::State& state) noexcept;

    // Gives the body the velocity that brings it to the character at the end of the step, so it stays with a character that moved, was teleported or stopped.
    void moveBody(float deltaSeconds);

    PhysicsWorld2D& world;
    Options options;
    Body2D body;
    std::unique_ptr<CharacterMotion2D> motion;
    math::Vec2 position{};
    bool grounded = false;
    bool onWall = false;
    bool onCeiling = false;
    core::Connection ending;
    core::Connection following;
    core::LifetimeSource lifetime;
};

} // namespace haylen::physics2d
