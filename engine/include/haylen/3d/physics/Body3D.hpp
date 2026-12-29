#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/3d/physics/CollisionFilter3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// Handle to a rigid body of a 3D world, in meters, kilograms and radians. Handles stay cheap to copy, report `false` from `isValid` once the body or its world is destroyed, even after a new world or body takes its place, and throw `std::logic_error` when used after that.
class Body3D final {
  public:
    enum class Type : std::uint8_t {
        Static,
        Kinematic,
        Dynamic,
    };

    // A discrete body moves in jumps of one step, and a body of linear cast sweeps its shape from where it was to where it goes, so a fast body never passes a thin wall.
    enum class MotionQuality : std::uint8_t {
        Discrete,
        LinearCast,
    };

    // The friction of a body that names none, that of a common floor, such as wood or concrete, as in 2D physics.
    static constexpr float kDefaultFriction = 0.6F;

    // The bounds of the place of a body and of its center of mass along an axis in meters, of its mass in kilograms and of its inertia, past which the numbers of a step overflow.
    static constexpr float kMaxCoordinate = 1.0e12F;
    static constexpr float kMinMass = 1.0e-9F;
    static constexpr float kMaxMass = 1.0e15F;
    static constexpr float kMinInertia = 1.0e-20F;
    static constexpr float kMaxInertia = 1.0e20F;

    // Whether a place and a mass lie within these bounds, which everything that places a body or gives it a mass checks.
    [[nodiscard]] static bool holdsPlace(math::Vec3 value) noexcept;
    [[nodiscard]] static bool holdsMass(float value) noexcept;

    // How the friction or restitution of two touching bodies combine. Of the rules of the two bodies, the one that comes later in this list wins.
    enum class CombineRule : std::uint8_t {
        Average,
        Minimum,
        Multiply,
        Maximum,
    };

    // A body locked along an axis of the world keeps its place on that axis, and a body locked around an axis keeps its rotation around it, whatever pushes it, while it moves freely along the others. A body keeps at least one axis free.
    struct MotionLocks {
        bool x = false;
        bool y = false;
        bool z = false;
        bool rotationX = false;
        bool rotationY = false;
        bool rotationZ = false;

        [[nodiscard]] friend bool operator==(const MotionLocks&, const MotionLocks&) noexcept = default;
    };

    struct Transform {
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
    };

    // The events that a body raises, which a world reports after each step. A contact begins and ends for a pair when either body has `contact`, continues when either has `persist`, and hits when either has `hit` and the bodies close in faster than the hit threshold of the world. A sensor reports a visitor when both have `sensor`, and a body reports that it woke or fell asleep with `sleep`.
    struct Events {
        bool contact = true;
        bool persist = false;
        bool hit = false;
        bool sensor = true;
        bool sleep = false;

        [[nodiscard]] friend bool operator==(const Events&, const Events&) noexcept = default;
    };

    // A body takes the mass and inertia of its shape and density unless the options give them. The inertia is the diagonal of the inertia around the center of mass along the axes of the body, in kilograms times square meters, and setting the mass alone scales the inertia of the shape to it. The center of mass moves the point the body turns around, away from where its shape puts it. A kinematic body or a sensor that collides with static bodies also meets static and kinematic bodies, such as a trigger that finds the walls. Unset internal edge removal takes the setting of the world. Speeds are in meters per second and radians per second.
    struct Options {
        Type type = Type::Dynamic;
        std::shared_ptr<const CollisionShape3D> shape{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 linearVelocity{};
        math::Vec3 angularVelocity{};
        MotionQuality motionQuality = MotionQuality::Discrete;
        MotionLocks locks{};
        std::optional<float> mass{};
        std::optional<math::Vec3> inertia{};
        std::optional<math::Vec3> centerOfMass{};
        float linearDamping = 0.05F;
        float angularDamping = 0.05F;
        float gravityScale = 1.0F;
        float maxLinearSpeed = 500.0F;
        float maxAngularSpeed = 47.1238898F;
        float friction = kDefaultFriction;
        float restitution = 0.0F;
        CombineRule frictionCombine = CombineRule::Average;
        CombineRule restitutionCombine = CombineRule::Average;
        bool sleepEnabled = true;
        bool sensor = false;
        bool collideWithStatic = false;
        std::optional<bool> enhancedInternalEdgeRemoval{};
        bool enabled = true;
        CollisionFilter3D filter{};
        Events events{};

        // The structs of the contract that a backend of a plugin reads while it makes the body, such as the material of a solver of its own, which the call borrows. A backend refuses a struct that it does not know and whose writer marks it as required with `core::ContractError` of `HAYLEN_RESULT_UNSUPPORTED`.
        const HaylenStruct* next = nullptr;

        // Throws `std::invalid_argument` with a sentence that names the option for a value that is not finite or out of its range, a shape of another backend than `backend` and a shape or locks that do not suit the type.
        void validate(std::string_view backend) const;
    };

    // The water that floats a body, whose surface passes through the point with the normal, which points up out of the water. The buoyancy is the density of the water over that of the body, so 1 floats it level and more lifts it, the drags slow its motion and its turn in the water, from about 0.5 and 0.01, and the flow is the velocity of the water in meters per second.
    struct Water {
        math::Vec3 surface{};
        math::Vec3 normal{0.0F, 1.0F, 0.0F};
        float buoyancy = 1.0F;
        float linearDrag = 0.5F;
        float angularDrag = 0.01F;
        math::Vec3 flow{};
    };

    // The vectors of a body that `Simulation3D` reads and writes. The world center is where the center of mass is in the world, and only reads.
    enum class Vector : std::uint8_t {
        LinearVelocity,
        AngularVelocity,
        CenterOfMass,
        Inertia,
        WorldCenter,
    };

    // The numbers of a body that `Simulation3D` reads and writes.
    enum class Value : std::uint8_t {
        Mass,
        LinearDamping,
        AngularDamping,
        GravityScale,
        MaxLinearSpeed,
        MaxAngularSpeed,
        Friction,
        Restitution,
    };

    // The switches of a body that `Simulation3D` reads and writes.
    enum class Flag : std::uint8_t {
        SleepEnabled,
        Awake,
        Sensor,
        CollideWithStatic,
        EnhancedInternalEdgeRemoval,
        Enabled,
    };

    // What a push gives a body: a force and a torque act over the next step, and an impulse and an angular impulse change its velocities at once.
    enum class Push : std::uint8_t {
        Force,
        Impulse,
        Torque,
        AngularImpulse,
    };

    enum class Material : std::uint8_t {
        Friction,
        Restitution,
    };

    Body3D() = default;
    // A handle names its world by the key of its slot and generation, which `PhysicsWorld3D` hands out, and its body by the id of the simulation.
    Body3D(PhysicsWorld3D* owner, std::uint64_t worldKey, std::uint64_t bodyId) noexcept : world(owner), key(worldKey), id(bodyId) {}

    static void describe(core::TypeBuilder<Body3D>& type);

    [[nodiscard]] bool isValid() const noexcept;

    // Destroys the body with the joints that hold it. Destroying a destroyed body does nothing. The body of a character or a vehicle goes with its owner, so destroying it, changing its type or changing its shape throws `std::logic_error`.
    void destroy();

    // A static body never moves, a kinematic body moves only as its velocity or `moveTo` says, and a dynamic body moves by every force and contact. Throws `std::invalid_argument` when the shape does not suit the type, as `PhysicsWorld3D::addBody` says.
    [[nodiscard]] Type getType() const;
    void setType(Type value);
    [[nodiscard]] MotionQuality getMotionQuality() const;
    void setMotionQuality(MotionQuality value);
    [[nodiscard]] MotionLocks getMotionLocks() const;
    void setMotionLocks(const MotionLocks& value);

    [[nodiscard]] math::Vec3 getPosition() const;
    [[nodiscard]] math::Quat getRotation() const;
    [[nodiscard]] Transform getTransform() const;

    // Teleports the body, which suits spawning and respawning. A teleport skips every sweep and pushes out what the body lands in, so bodies that should push and carry others move with `moveTo` instead.
    void setPosition(math::Vec3 value);
    void setRotation(const math::Quat& value);
    void setTransform(const Transform& value);

    // Gives a kinematic or dynamic body the velocities that bring it to the transform after `seconds`, normally one fixed step, so a kinematic platform driven by a path or a tween pushes and carries what touches it. Throws `std::invalid_argument` unless the time is positive, and `std::logic_error` for a static body.
    void moveTo(const Transform& target, float seconds);

    // Throws `std::invalid_argument` for a velocity faster than the max speed of the body, and `std::logic_error` for a static body.
    [[nodiscard]] math::Vec3 getLinearVelocity() const;
    void setLinearVelocity(math::Vec3 value);
    [[nodiscard]] math::Vec3 getAngularVelocity() const;
    void setAngularVelocity(math::Vec3 value);

    // Returns the velocity of a world point that moves with the body, with the spin of the body, such as the speed of the ground under the feet of a character.
    [[nodiscard]] math::Vec3 getVelocityAt(math::Vec3 point) const;

    // A push that does not wake the body acts only while it is awake and leaves its sleep timer running, so a body that a steady push holds at rest still falls asleep, while one that wakes it starts the timer again.
    struct PushOptions {
        bool wake = true;
    };

    // A force or impulse at a world point also turns the body, and one without a point acts at the center of mass. Forces and torques act over the next step. Throws `std::logic_error` unless the body is dynamic.
    void applyForce(math::Vec3 force, std::optional<math::Vec3> point = std::nullopt, const PushOptions& options = kDefaultPush);
    void applyImpulse(math::Vec3 impulse, std::optional<math::Vec3> point = std::nullopt);
    void applyTorque(math::Vec3 torque, const PushOptions& options = kDefaultPush);
    void applyAngularImpulse(math::Vec3 impulse);

    // Floats the body in the water for the next step of `seconds`, under the gravity of the world, with the volume of it under the surface, and tells whether it floated the body, which it does when any of it lies under the surface. Water that does not wake the body floats it only while it is awake and leaves its sleep timer running, as a force that does not wake does, so a body that floats in still water falls asleep. Throws `std::logic_error` unless the body is dynamic, and `std::invalid_argument` for values that are not finite, a normal of zero, a negative buoyancy or drag or a time that is not positive.
    bool applyBuoyancy(const Water& water, float seconds, const PushOptions& options = kDefaultPush);

    // The mass in kilograms, the inertia around the center of mass along the axes of the body and the center of mass in the space of the body. Setting the mass alone scales the inertia with it, and `resetMass` takes every one from the shape and its density again. Throws `std::invalid_argument` for a mass or inertia that is not positive and finite.
    [[nodiscard]] float getMass() const;
    void setMass(float value);
    [[nodiscard]] math::Vec3 getInertia() const;
    void setInertia(math::Vec3 value);
    [[nodiscard]] math::Vec3 getCenterOfMass() const;
    void setCenterOfMass(math::Vec3 value);
    void resetMass();
    [[nodiscard]] math::Vec3 getWorldCenter() const;

    // The inverse of the inertia around the center of mass in the axes of the world, as the body is turned now, with nothing on the axes that its locks hold, such as for a helper that finds how a push at a point of the body moves that point. Throws `std::logic_error` unless the body is dynamic.
    [[nodiscard]] math::Mat3 getInverseInertia() const;

    // Throws `std::invalid_argument` for a value that is negative or not finite.
    [[nodiscard]] float getLinearDamping() const;
    void setLinearDamping(float value);
    [[nodiscard]] float getAngularDamping() const;
    void setAngularDamping(float value);
    [[nodiscard]] float getMaxLinearSpeed() const;
    void setMaxLinearSpeed(float value);
    [[nodiscard]] float getMaxAngularSpeed() const;
    void setMaxAngularSpeed(float value);
    [[nodiscard]] float getFriction() const;
    void setFriction(float value);
    [[nodiscard]] float getRestitution() const;
    void setRestitution(float value);

    // Throws `std::invalid_argument` for a scale that is not finite.
    [[nodiscard]] float getGravityScale() const;
    void setGravityScale(float value);

    // The friction or restitution of two touching bodies of the values by the rule, of which the one that comes later in `CombineRule` wins between the rules of the bodies.
    [[nodiscard]] static float combine(CombineRule rule, float first, float second) noexcept;

    [[nodiscard]] CombineRule getFrictionCombine() const;
    void setFrictionCombine(CombineRule value);
    [[nodiscard]] CombineRule getRestitutionCombine() const;
    void setRestitutionCombine(CombineRule value);

    [[nodiscard]] bool isSleepEnabled() const;
    void setSleepEnabled(bool value);
    [[nodiscard]] bool isAwake() const;
    void setAwake(bool value);
    [[nodiscard]] bool isSensor() const;
    void setSensor(bool value);
    [[nodiscard]] bool isCollidingWithStatic() const;
    void setCollideWithStatic(bool value);
    [[nodiscard]] bool hasEnhancedInternalEdgeRemoval() const;
    void setEnhancedInternalEdgeRemoval(bool value);

    // A body that is not enabled leaves the simulation with its state, so nothing touches it and it moves nowhere until it is enabled again.
    [[nodiscard]] bool isEnabled() const;
    void setEnabled(bool value);

    [[nodiscard]] Events getEvents() const;
    void setEvents(const Events& value);

    // The filter belongs to the whole body, so every part of its shape collides the same way.
    [[nodiscard]] CollisionFilter3D getFilter() const;
    void setFilter(const CollisionFilter3D& value);

    // Replaces the shape and takes the mass of the new shape unless the mass was set. Throws `std::invalid_argument` as `PhysicsWorld3D::addBody` does for the shape.
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> getShape() const;
    void setShape(std::shared_ptr<const CollisionShape3D> value);

    // Replaces the shape by one that differs from it only inside the box in the space of the body, such as a terrain with a new crater, so only the bodies in and right around the box wake, while `setShape` without a box wakes all that rest on the body. A box that leaves out a part that changed leaves a body that sleeps there in the air. Throws `std::invalid_argument` as `setShape` does and for a box that is empty or not finite.
    void setShape(std::shared_ptr<const CollisionShape3D> value, const math::Box3D& changed);

    // Returns the box that holds the body in the world.
    [[nodiscard]] math::Box3D getBounds() const;

    // The children of the own copy of a mutable compound that the body took, in the space of the body. Throws `std::logic_error` when the shape of the body is not a mutable compound and `std::out_of_range` for an index past the last child.
    [[nodiscard]] std::size_t getChildCount() const;
    std::size_t addChild(const CollisionShape3D::Child& child);
    void removeChild(std::size_t index);
    void setChildTransform(std::size_t index, const Transform& value);

    [[nodiscard]] std::uint64_t getId() const noexcept {
        return id;
    }
    [[nodiscard]] std::uint64_t getWorldKey() const noexcept {
        return key;
    }
    [[nodiscard]] PhysicsWorld3D* getWorld() const noexcept {
        return world;
    }
    [[nodiscard]] friend bool operator==(const Body3D& lhs, const Body3D& rhs) noexcept {
        return lhs.key == rhs.key && lhs.id == rhs.id;
    }

  private:
    static const PushOptions kDefaultPush;

    // A rotation may be off a length of one by this much.
    static constexpr float kRotationTolerance = 1.0e-3F;

    // Returns the world of a live body. Throws `std::logic_error` once the world or the body is destroyed.
    [[nodiscard]] PhysicsWorld3D& checkedWorld() const;
    void requireDynamic(std::string_view action) const;
    void requireOwnBody() const;
    void requireMutableCompound() const;

    static void requireNonNegative(std::string_view what, float value);
    static void requireFinite(std::string_view what, float value);
    static void requireFinite(std::string_view what, math::Vec3 value);
    static void requirePlace(std::string_view what, math::Vec3 value);
    static void requireMass(float value);
    static void requireInertia(math::Vec3 value);
    static void requireRotation(std::string_view what, const math::Quat& value);
    static void requireSpeed(math::Vec3 velocity, float limit, std::string_view what, std::string_view option);
    static void requireTransform(const Transform& value);
    static void requireShape(const std::shared_ptr<const CollisionShape3D>& shape, Type type, std::string_view backend);
    static void requireFreeAxis(const MotionLocks& locks);

    PhysicsWorld3D* world = nullptr;
    std::uint64_t key = 0;
    std::uint64_t id = 0;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::Body3D::Type> : EnumTable<haylen::physics3d::Body3D::Type> {
    static constexpr std::array<Entry, 3> kNames{{{"static", Value::Static}, {"kinematic", Value::Kinematic}, {"dynamic", Value::Dynamic}}};
};

template <> struct EnumNames<haylen::physics3d::Body3D::MotionQuality> : EnumTable<haylen::physics3d::Body3D::MotionQuality> {
    static constexpr std::array<Entry, 2> kNames{{{"discrete", Value::Discrete}, {"linearCast", Value::LinearCast}}};
};

template <> struct EnumNames<haylen::physics3d::Body3D::CombineRule> : EnumTable<haylen::physics3d::Body3D::CombineRule> {
    static constexpr std::array<Entry, 4> kNames{{{"average", Value::Average}, {"minimum", Value::Minimum}, {"multiply", Value::Multiply}, {"maximum", Value::Maximum}}};
};

} // namespace haylen::core
