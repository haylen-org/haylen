#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsMaterial2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class PhysicsWorld2D;
struct ContactEvent2D;

// Handle to a rigid body. Every length is in world units and every mass in kilograms, so forces and impulses scale with world units and torques, inertias and angular impulses with squared world units, and the world converts them all to meters for the solver.
class Body2D final {
  public:
    enum class Type : std::uint8_t {
        Static,
        Kinematic,
        Dynamic,
    };

    // A body locked along an axis of the world keeps its position on that axis, and a body locked in rotation keeps its angle, whatever pushes it, while it still moves freely along the others.
    struct MotionLocks {
        bool x = false;
        bool y = false;
        bool rotation = false;
    };

    // The events that a body raises, which a world reports after each step. A contact begins and ends when either body has `contact`, continues when either has `persist`, and hits when either has `hit` and the bodies close in faster than the hit threshold of the world. A sensor reports a visitor when both have `sensor`, and a body reports that it woke or fell asleep with `sleep`.
    struct Events {
        bool contact = true;
        bool persist = false;
        bool hit = true;
        bool sensor = true;
        bool sleep = false;

        [[nodiscard]] friend bool operator==(const Events&, const Events&) noexcept = default;
    };

    // Where a body is in the world and its angle in radians.
    struct Transform {
        math::Vec2 position{};
        float rotation = 0.0F;
    };

    // A closed outline joins its last point back to the first one, and an open outline is a line through its points.
    struct Outline {
        std::vector<math::Vec2> points{};
        bool closed = false;
    };

    // A body takes its shape, or no shape until it takes one, with the material, the filter, the sensor flag and the events that every part of its shape shares unless a child of a compound gives its own. A bullet sweeps against dynamic and kinematic bodies too, so a fast projectile never passes a thin moving wall. Fast rotation, which only creation sets, lifts the limit of an eighth of a turn per step that fast wheels pass. The sleep threshold is the speed in world units per second below which the body may fall asleep, 0.05 meters per second when unset. The continuous threshold is the share of the distance at which a body could pass through a surface in one step that it may move in one step before continuous collision sweeps it, 0.5 by default, so a lower one sweeps slower bodies too.
    struct Options {
        Type type = Type::Dynamic;
        std::shared_ptr<const CollisionShape2D> shape{};
        PhysicsMaterial2D material{};
        CollisionFilter2D filter{};
        bool sensor = false;
        Events events{};
        math::Vec2 position{};
        float rotation = 0.0F;
        math::Vec2 linearVelocity{};
        float angularVelocity = 0.0F;
        float linearDamping = 0.0F;
        float angularDamping = 0.0F;
        float gravityScale = 1.0F;
        MotionLocks locks{};
        bool bullet = false;
        float continuousThreshold = 0.5F;
        bool fastRotation = false;
        bool sleepEnabled = true;
        std::optional<float> sleepVelocity{};
        // The structs of the contract that a backend of a plugin reads while it makes the body, such as the material of a solver of its own, which the call borrows. A backend refuses a struct that it does not know and whose writer marks it as required with `core::ContractError` of `HAYLEN_RESULT_UNSUPPORTED`.
        const HaylenStruct* next = nullptr;
    };

    // The mass in kilograms, the center of mass in the space of the body and the rotational inertia around that center in kilograms times squared world units.
    struct MassData {
        float mass = 0.0F;
        math::Vec2 center{};
        float inertia = 0.0F;

        [[nodiscard]] friend bool operator==(const MassData&, const MassData&) noexcept = default;
    };

    Body2D() = default;
    // A handle remembers the key of its world, so it turns invalid once that world is destroyed, even after a new world takes its slot.
    Body2D(PhysicsWorld2D* owner, std::uint64_t handle) noexcept;

    // Registers the properties of a body, which the inspector shows and plugins reach through `haylen.core.Types`.
    static void describe(core::TypeBuilder<Body2D>& type);

    [[nodiscard]] bool isValid() const noexcept;
    [[nodiscard]] Type getType() const;
    void setType(Type value);
    [[nodiscard]] math::Vec2 getPosition() const;
    [[nodiscard]] float getRotation() const;

    // Teleports the body, which suits spawning and respawning. A teleport skips every sweep and shoves what the body lands in, so bodies that should push and carry others move with `moveTo` instead.
    void setTransform(math::Vec2 position, float rotation);
    void setPosition(math::Vec2 value);
    void setRotation(float value);

    // Gives the body the velocity that brings it to the transform after `seconds`, normally one fixed step, so a kinematic platform driven by a path or a tween pushes and carries what touches it. Throws `std::invalid_argument` unless the time is positive.
    void moveTo(math::Vec2 position, float rotation, float seconds);

    [[nodiscard]] math::Vec2 getLinearVelocity() const;
    void setLinearVelocity(math::Vec2 value);
    [[nodiscard]] float getAngularVelocity() const;
    void setAngularVelocity(float value);

    // Returns the velocity of a world point that moves with the body, which includes the spin of the body, such as the speed of the ground under the feet of a character.
    [[nodiscard]] math::Vec2 getVelocityAt(math::Vec2 point) const;

    // The mass, center of mass and inertia come from the density and area of the shapes until they are set, and `resetMass` computes them from the shapes again. Setting the mass alone scales the inertia with it. Throws `std::invalid_argument` for a negative or infinite mass or inertia.
    [[nodiscard]] MassData getMassData() const;
    void setMassData(const MassData& value);
    void resetMass();
    [[nodiscard]] float getMass() const;
    void setMass(float value);
    [[nodiscard]] math::Vec2 getCenterOfMass() const;
    void setCenterOfMass(math::Vec2 value);
    [[nodiscard]] float getInertia() const;
    void setInertia(float value);
    [[nodiscard]] math::Vec2 getWorldCenter() const;

    // A push that does not wake the body acts only while it is awake and leaves its sleep timer running, so a body that a steady push holds at rest still falls asleep, while one that wakes it starts the timer again.
    struct PushOptions {
        bool wake = true;
    };

    void applyForce(math::Vec2 force, std::optional<math::Vec2> point = std::nullopt, const PushOptions& options = kDefaultPush);
    void applyImpulse(math::Vec2 impulse, std::optional<math::Vec2> point = std::nullopt);
    void applyTorque(float torque, const PushOptions& options = kDefaultPush);
    void applyAngularImpulse(float impulse);

    [[nodiscard]] float getLinearDamping() const;
    void setLinearDamping(float value);
    [[nodiscard]] float getAngularDamping() const;
    void setAngularDamping(float value);
    [[nodiscard]] float getGravityScale() const;
    void setGravityScale(float value);
    [[nodiscard]] MotionLocks getMotionLocks() const;
    void setMotionLocks(const MotionLocks& value);
    [[nodiscard]] bool isBullet() const;
    void setBullet(bool value);
    // Throws `std::invalid_argument` for a threshold that is negative or not finite.
    [[nodiscard]] float getContinuousThreshold() const;
    void setContinuousThreshold(float value);
    [[nodiscard]] bool isAwake() const;
    void setAwake(bool value);
    [[nodiscard]] bool isSleepEnabled() const;
    void setSleepEnabled(bool value);
    [[nodiscard]] float getSleepVelocity() const;
    void setSleepVelocity(float value);
    [[nodiscard]] bool isEnabled() const;
    void setEnabled(bool value);

    // Lets the body pass through every one-way platform for `seconds`, and through a platform it is still inside after that until it leaves it, which drops a character through the platform it stands on and onto the next one. Throws `std::invalid_argument` for a negative time.
    void dropThrough(float seconds);

    // Replaces the shape, whose parts give the body the mass of their density and area again. Throws `std::invalid_argument` when the world cannot build a part at its scale, such as a polygon or a segment thinner than the collision margin of the world, or a chain whose points sit closer than it, and for a sensor with a chain.
    [[nodiscard]] std::shared_ptr<const CollisionShape2D> getShape() const;
    void setShape(std::shared_ptr<const CollisionShape2D> value);

    // The children of the own compound of the body, in the space of the body. A body without a shape takes a compound of its own with its first child. Throws `std::logic_error` when the shape of the body is not a compound, `std::out_of_range` for an index past the last child, and as `setShape` does for the child.
    [[nodiscard]] std::size_t getChildCount() const;
    std::size_t addChild(const CollisionShape2D::Child& child);
    void removeChild(std::size_t index);

    // Takes out the children at the indices, in ascending order, and adds others after those that stay, which costs one walk of the compound however many change, and returns the index of the first new one. Throws as `addChild` and `removeChild` do, and leaves the body with the children it had.
    std::size_t changeChildren(std::span<const std::uint32_t> removed, std::span<const CollisionShape2D::Child> added);

    // The material, filter and sensor flag belong to every part of the shape that takes no value of its own. Throws `std::invalid_argument` for a material that `PhysicsMaterial2D::validate` refuses and for a sensor with a chain.
    [[nodiscard]] PhysicsMaterial2D getMaterial() const;
    void setMaterial(const PhysicsMaterial2D& value);
    [[nodiscard]] CollisionFilter2D getFilter() const;
    void setFilter(const CollisionFilter2D& value);
    [[nodiscard]] bool isSensor() const;
    void setSensor(bool value);
    [[nodiscard]] Events getEvents() const;
    void setEvents(const Events& value);

    // Returns the bodies inside the sensor parts of the body now, each once, which stays right through teleports and destroyed visitors where counting events would not.
    [[nodiscard]] std::vector<Body2D> getOverlaps() const;

    // Returns the box that holds every part of the body in the world, with the small collision margin of the world.
    [[nodiscard]] math::Rect2D getBounds() const;

    // Returns the contacts of the parts of the body that touch now, as the last step solved them, each read from this body: the body is `first`, its child `firstShape`, and the normal points from it toward the other body.
    [[nodiscard]] std::vector<ContactEvent2D> getContacts() const;

    // Returns the outlines of every part in world space for drawing: the corners of a polygon, a circle or a capsule traced with short straight steps, the line of a segment and each chain as one outline that a loop closes, while open chains that go on where another one ends make one outline.
    [[nodiscard]] std::vector<Outline> getOutlines() const;
    void destroy();

    // Moves the body to another world, where it obeys that world from then on. It keeps its type, place, velocities, damping, gravity scale, flags, mass, shape, material, filter, sensor flag and events, in world units, so worlds of different scales keep its size and speed. The body of this world is destroyed with its joints, which cannot cross worlds. Returns the body in the other world. Throws `std::invalid_argument` when the world is the one the body is in.
    Body2D moveToWorld(PhysicsWorld2D& target);

    [[nodiscard]] std::uint64_t getId() const noexcept {
        return id;
    }
    [[nodiscard]] std::uint64_t getWorldKey() const noexcept {
        return worldKey;
    }
    [[nodiscard]] PhysicsWorld2D* getWorld() const noexcept {
        return world;
    }
    [[nodiscard]] bool operator==(const Body2D& other) const noexcept {
        return worldKey == other.worldKey && id == other.id;
    }

  private:
    static const PushOptions kDefaultPush;

    // Returns the world of a live body. Throws `std::logic_error` once the world or the body was destroyed.
    [[nodiscard]] PhysicsWorld2D& checkedWorld() const;
    // Returns the children of the compound of the body, which a body without a shape has none of. Throws `std::logic_error` for a shape of another kind.
    [[nodiscard]] CollisionShape2D::Compound readCompound() const;

    PhysicsWorld2D* world = nullptr;
    std::uint64_t worldKey = 0;
    std::uint64_t id = 0;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::Body2D::Type> : EnumTable<haylen::physics2d::Body2D::Type> {
    static constexpr std::array<Entry, 3> kNames{{{"static", Value::Static}, {"kinematic", Value::Kinematic}, {"dynamic", Value::Dynamic}}};
};

} // namespace haylen::core
