#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class World;
class CharacterMotion3D;

// A character of a 3D world that moves by its velocity before every step, in C++, through the collision of its shape instead of the solver, so it stands still on slopes it can climb, slides down steeper ones, steps up stairs, sticks to the floor going down, rides moving platforms with their velocity and pushes the bodies it walks into with its strength. Characters of a world block each other. A character has a body of the world that moves with it, so bodies, rigid characters and queries meet it as they meet any body, unless its options turn the body off, and then bodies meet it only as it pushes them and queries never find it. The character moves every step of its world until it is destroyed, so it must go before its world.
class Character3D final {
  public:
    // A character stands on ground it can climb, leans on ground steeper than its slope, touches something that does not hold it, or touches nothing.
    enum class GroundState : std::uint8_t {
        OnGround,
        OnSteepGround,
        NotSupported,
        InAir,
    };

    // The shape needs a volume, and the up direction is a unit vector. The body of the character is a kinematic body of the world that moves with it, which takes the shape of the character, or `innerShape` when it names one, and the category and the mask of the options, and `innerBody = false` makes the character without one. The slope is the steepest angle in radians it walks up, the step height how high a stair it steps onto in meters, and the floor distance how far down it sticks to the floor as it walks down slopes and stairs, where 0 turns either off. The mass in kilograms and the strength in newtons decide how hard it pushes bodies. The padding keeps it that far from the geometry, the recovery speed is the share of an overlap that it resolves in each step, and the predictive distance is how far outside its shape it looks for contacts. With gravity, the world pulls the character while nothing holds it, and the category and mask say what it collides with, as for a body.
    struct Options {
        std::shared_ptr<const CollisionShape3D> shape{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 up{0.0F, 1.0F, 0.0F};
        float maxSlopeAngle = 50.0F * math::Math::kPi / 180.0F;
        float stepHeight = 0.4F;
        float floorDistance = 0.5F;
        float mass = 70.0F;
        float strength = 100.0F;
        float padding = 0.02F;
        float recoverySpeed = 1.0F;
        float predictiveDistance = 0.1F;
        bool gravity = true;
        std::uint32_t category = 1;
        std::uint32_t mask = ~std::uint32_t{0};
        bool innerBody = true;
        std::shared_ptr<const CollisionShape3D> innerShape{};
        bool enabled = true;
    };

    // Where the character stands: the state, the point it touches, the normal of the ground, which faces the character, the velocity of the ground at that point, and the body it stands on, or nothing.
    struct Ground {
        GroundState state = GroundState::InAir;
        math::Vec3 position{};
        math::Vec3 normal{};
        math::Vec3 velocity{};
        std::optional<Body> body{};
    };

    // Throws `std::invalid_argument` with a sentence that names the option for a missing shape, a shape or an inner shape without a volume or of another backend, an up direction that is not a unit vector, a position or rotation that a query refuses and values that are negative or not finite, `std::length_error` when the world holds `maxBodies` bodies already and the character needs a body, and `std::logic_error` once the world is destroyed.
    Character3D(World& owner, Options settings);
    ~Character3D();

    Character3D(const Character3D&) = delete;
    Character3D& operator=(const Character3D&) = delete;

    [[nodiscard]] static std::optional<GroundState> groundStateFromName(std::string_view name) noexcept;
    [[nodiscard]] static std::string_view groundStateName(GroundState value) noexcept;

    // Stops the character at once. Destroying a destroyed character does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return motion != nullptr;
    }

    // Moves the character by its velocity now, as the step does. Throws `std::logic_error` once the character is destroyed.
    void update(float deltaSeconds);

    // The velocity of the character itself, in meters per second, without that of the ground it rides. On ground it can climb, the character walks along the ground at the full length of the sideways part of its velocity, uphill and downhill alike, and keeps that sideways velocity. The character falls by adding gravity to it while nothing holds it, it slides down ground steeper than its slope, and a move keeps the share of it that the geometry let through, so a character that runs into a wall stops along the wall.
    [[nodiscard]] math::Vec3 getVelocity() const;
    void setVelocity(math::Vec3 value);

    // Teleports the character. Throws as the options do for the value.
    [[nodiscard]] Body::Transform getTransform() const;
    void setTransform(const Body::Transform& value);

    [[nodiscard]] Ground getGround() const;
    [[nodiscard]] bool isOnGround() const;

    // Switches to another shape unless the new shape overlaps the geometry around the character, such as standing up under a low ceiling, and tells whether it switched. A body that takes the shape of the character switches with it. Throws as the options do for the shape.
    bool setShape(std::shared_ptr<const CollisionShape3D> value);

    // The body that moves with the character, or nothing for a character without one. The body goes with the character.
    [[nodiscard]] std::optional<Body> getBody() const;

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Changes every option but the shape, the position, the rotation and the body, which their own setters and the body change. Throws as the constructor does.
    void setOptions(const Options& value);

  private:
    static const std::array<std::pair<std::string_view, GroundState>, 4> kGroundStateNames;

    // A speed below which a velocity points nowhere, in meters per second.
    static constexpr float kStill = 1.0e-6F;

    void check(const Options& value) const;
    void checkShape(const std::shared_ptr<const CollisionShape3D>& value) const;
    void requireLive() const;

    World& world;
    Options options;
    std::uint64_t hook = 0;
    std::unique_ptr<CharacterMotion3D> motion;
    std::optional<Body> body;
    math::Vec3 velocity{};
};

} // namespace haylen::physics3d
