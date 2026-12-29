#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CharacterGround3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/WorldHelper3D.hpp"
#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;
class RigidCharacterMotion3D;

// A character of a 3D world that is a dynamic body whose rotation stays locked, so the solver moves it: gravity pulls it, bodies push it and it pushes them by its mass, and it meets virtual characters through their bodies. After every step it finds the ground it stands on, as a virtual character does, and its velocity is the velocity of its body. It neither walks stairs nor sticks to the floor, which a `Character3D` does. The character lives until it or its world is destroyed, and the object of the world must outlive it.
class RigidCharacter3D final : public std::enable_shared_from_this<RigidCharacter3D>, public WorldHelper3D {
  public:
    // The shape needs a volume, and the up direction is a unit vector. The slope is the steepest angle in radians it stands on. The mass in kilograms, the friction, the gravity scale and the category and mask are those of its body, which change through the body once it is made. The body grips with its own friction at most, on any ground, and with less on ground that has less.
    struct Options {
        std::shared_ptr<const CollisionShape3D> shape{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 up{0.0F, 1.0F, 0.0F};
        float maxSlopeAngle = 50.0F * math::Math::kPi / 180.0F;
        float mass = 70.0F;
        float friction = 0.2F;
        float gravityScale = 1.0F;
        std::uint32_t category = 1;
        std::uint32_t mask = ~std::uint32_t{0};
    };

    // Throws `std::invalid_argument` with a sentence that names the option for a missing shape, a shape without a volume or of another backend, an up direction that is not a unit vector, a position or rotation that a query refuses and a mass, friction or gravity scale that is negative or not finite, `std::length_error` when the world holds `maxBodies` bodies already, and `std::logic_error` once the world is destroyed.
    RigidCharacter3D(PhysicsWorld3D& owner, Options settings);
    ~RigidCharacter3D() override;

    RigidCharacter3D(const RigidCharacter3D&) = delete;
    RigidCharacter3D& operator=(const RigidCharacter3D&) = delete;

    static void describe(core::TypeBuilder<RigidCharacter3D>& type);

    // Takes the body of the character out of the world at once. Destroying a destroyed character does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return motion != nullptr;
    }

    // The lifetime of the character, which ends as it is destroyed, for what follows it without owning it.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

    // The world of the character, which an ended character may have outlived.
    [[nodiscard]] PhysicsWorld3D& getWorld() const noexcept {
        return world;
    }

    // The velocity of the body of the character, in meters per second, which the solver changes as gravity and contacts act on it. Throws `std::logic_error` once the character is destroyed, and `std::invalid_argument` for a velocity that is not finite.
    [[nodiscard]] math::Vec3 getVelocity() const;
    void setVelocity(math::Vec3 value);

    // Teleports the character. Throws as the options do for the value.
    [[nodiscard]] Body3D::Transform getTransform() const;
    void setTransform(const Body3D::Transform& value);

    // The ground as the last step left it.
    [[nodiscard]] CharacterGround3D getGround() const;
    [[nodiscard]] bool isOnGround() const;

    // Switches to another shape unless the new shape overlaps the geometry around the character, such as standing up under a low ceiling, and tells whether it switched. Throws as the options do for the shape.
    bool switchShape(std::shared_ptr<const CollisionShape3D> value);

    // The body of the character, a dynamic body of the world. Its category, mask, friction, events and data change through it, and it goes with the character.
    [[nodiscard]] Body3D getBody() const;

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Changes the up direction and the slope. The other options are those of the body, so a change to them throws `std::invalid_argument`, as the constructor does for a value out of range.
    void setOptions(const Options& value);

    // The state of the helper, as `WorldHelper3D` describes.
    void saveState(WorldState3D::Writer& state) const override;
    [[nodiscard]] bool restoreState(WorldState3D::Reader& state) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    friend class PhysicsWorld3D;

    // The name of the helper in the layout of a world.
    static constexpr std::string_view kStateKind = "rigidCharacter3d";

    void check(const Options& value) const;
    void requireLive() const;

    PhysicsWorld3D& world;
    Options options;
    core::LifetimeSource lifetime;
    core::Connection hook;
    core::Connection ending;
    std::unique_ptr<RigidCharacterMotion3D> motion;
    Body3D body;
};

} // namespace haylen::physics3d
