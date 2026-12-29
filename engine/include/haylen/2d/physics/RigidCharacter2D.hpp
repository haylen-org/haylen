#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CharacterGround2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/WorldHelper2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class PhysicsWorld2D;
struct ContactEvent2D;

// A character of a 2D world that is a dynamic body whose rotation stays locked, so the solver moves it: gravity pulls it, bodies push it and it pushes them by its mass. It tells the ground it stands on as a `Character2D` does, from the contacts of its body in the last step, and its velocity is the velocity of its body. It neither climbs steps nor sticks to the floor, which a `Character2D` does. The character lives until it, its body or its world is destroyed, and the object of the world must outlive it.
class RigidCharacter2D final : public std::enable_shared_from_this<RigidCharacter2D>, public WorldHelper2D {
  public:
    // The shape needs an area. The slope is the steepest angle in radians it stands on. The mass in kilograms, the friction, the gravity scale and the filter are those of its body, which change through the body once it is made.
    struct Options {
        std::shared_ptr<const CollisionShape2D> shape{};
        math::Vec2 position{};
        float maxSlopeAngle = 0.87F;
        float mass = 70.0F;
        float friction = 0.2F;
        float gravityScale = 1.0F;
        CollisionFilter2D filter{};
    };

    static void describe(core::TypeBuilder<RigidCharacter2D>& type);

    // Throws `std::invalid_argument` with a sentence that names the option for a missing shape or one without an area, a mass, friction or gravity scale that is negative or not finite and a slope that is negative or not below half pi radians, and `std::logic_error` once the world is destroyed.
    RigidCharacter2D(PhysicsWorld2D& owner, const Options& settings);
    ~RigidCharacter2D() override;

    RigidCharacter2D(const RigidCharacter2D&) = delete;
    RigidCharacter2D& operator=(const RigidCharacter2D&) = delete;

    // Takes the body of the character out of the world at once. Destroying a destroyed character does nothing.
    void destroy();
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

    // The velocity of the body of the character, in world units per second, which the solver changes as gravity and contacts act on it. Throws `std::logic_error` once the character is destroyed.
    [[nodiscard]] math::Vec2 getVelocity() const;
    void setVelocity(math::Vec2 value);

    // Setting the position teleports the character. Throws `std::logic_error` once the character is destroyed.
    [[nodiscard]] math::Vec2 getPosition() const;
    void setPosition(math::Vec2 value);

    // The ground as the last step left it, so a character that was just made stands in the air. A destroyed character stands in the air too.
    [[nodiscard]] CharacterGround2D getGround() const;
    [[nodiscard]] bool isOnGround() const;

    // Switches to another shape unless the new shape overlaps the geometry around the character, such as standing up under a low ceiling, and tells whether it switched. The mass stays. Throws as the options do for the shape.
    bool switchShape(std::shared_ptr<const CollisionShape2D> value);
    [[nodiscard]] std::shared_ptr<const CollisionShape2D> getShape() const;

    // The body of the character, a dynamic body of the world. Its filter, friction, events and mass change through it, and it goes with the character.
    [[nodiscard]] Body2D getBody() const noexcept {
        return body;
    }

    [[nodiscard]] float getMaxSlopeAngle() const noexcept {
        return maxSlopeAngle;
    }
    void setMaxSlopeAngle(float value);

    // The state of the helper, as `WorldHelper2D` describes.
    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte>& bytes) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    // The name of the helper in the layout of a world.
    static constexpr std::string_view kStateKind = "rigidCharacter2d";

    // The length in meters that counts as touching: how far a new shape may reach into what the character touches, since bodies at rest overlap a little, and how far apart the points that carry the character may lie from the ground.
    static constexpr float kTouchMargin = 0.02F;

    static void checkShape(const std::shared_ptr<const CollisionShape2D>& value);

    // Returns the shape with every outline drawn in by the margin in world units, as far as its size allows.
    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> shrink(const CollisionShape2D& shape, float margin);
    [[nodiscard]] Body2D requireBody() const;

    // The middle of the points of a contact that carry the character.
    [[nodiscard]] math::Vec2 getStandingPoint(const ContactEvent2D& contact) const;

    PhysicsWorld2D& world;
    Body2D body;
    float maxSlopeAngle = 0.0F;
    core::Connection ending;
    core::LifetimeSource lifetime;
};

} // namespace haylen::physics2d
