#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/physics/ContactManifold2D.hpp"
#include "haylen/2d/physics/Shape.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class PhysicsWorld2D;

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

    // A bullet sweeps against dynamic and kinematic bodies too, so a fast projectile never passes a thin moving wall. Fast rotation, which only creation sets, lifts the limit of an eighth of a turn per step that fast wheels pass. The sleep threshold is the speed in world units per second below which the body may fall asleep, 0.05 meters per second when unset. The continuous threshold is the share of the distance at which a body could pass through a surface in one step that it may move in one step before continuous collision sweeps it, 0.5 by default, so a lower one sweeps slower bodies too.
    struct Options {
        Type type = Type::Dynamic;
        math::Vec2 position{};
        float rotation = 0.0F;
        math::Vec2 velocity{};
        float angularVelocity = 0.0F;
        float linearDamping = 0.0F;
        float angularDamping = 0.0F;
        float gravityScale = 1.0F;
        MotionLocks locks{};
        bool bullet = false;
        float continuousThreshold = 0.5F;
        bool fastRotation = false;
        bool sleepEnabled = true;
        std::optional<float> sleepThreshold{};
    };

    // The mass in kilograms, the center of mass in the space of the body and the rotational inertia around that center in kilograms times squared world units.
    struct MassData {
        float mass = 0.0F;
        math::Vec2 center{};
        float inertia = 0.0F;
    };

    // A contact of the body that touches now: its own shape, the other shape and what the contact did in the last step, read from this body, so the normal points from its shape toward the other one and the relative velocity is that of the other body.
    struct Contact {
        Shape shape;
        Shape other;
        ContactManifold2D manifold;
    };

    Body2D() = default;
    // A handle remembers the generation of its world, so it turns invalid once that world is destroyed, even after a new world reuses its slot.
    Body2D(PhysicsWorld2D* owner, std::uint64_t handle) noexcept;

    [[nodiscard]] bool isValid() const noexcept;
    [[nodiscard]] Type getType() const;
    void setType(Type value);
    [[nodiscard]] math::Vec2 getPosition() const;
    [[nodiscard]] float getRotation() const;

    // Teleports the body, which suits spawning and respawning. A teleport skips every sweep and shoves what the body lands in, so bodies that should push and carry others move with `moveTo` instead.
    void setTransform(math::Vec2 position, float rotation);

    // Gives the body the velocity that brings it to the transform after `seconds`, normally one fixed step, so a kinematic platform driven by a path or a tween pushes and carries what touches it. Throws `std::invalid_argument` unless the time is positive.
    void moveTo(math::Vec2 position, float rotation, float seconds);

    [[nodiscard]] math::Vec2 getVelocity() const;
    void setVelocity(math::Vec2 value);
    [[nodiscard]] float getAngularVelocity() const;
    void setAngularVelocity(float value);

    // Returns the velocity of a world point that moves with the body, which includes the spin of the body, such as the speed of the ground under the feet of a character.
    [[nodiscard]] math::Vec2 getVelocityAt(math::Vec2 point) const;

    // The mass, center of mass and inertia come from the density and area of the shapes until they are set, and `resetMassData` computes them from the shapes again. Setting the mass alone scales the inertia with it. Throws `std::invalid_argument` for a negative or infinite mass or inertia.
    [[nodiscard]] MassData getMassData() const;
    void setMassData(const MassData& value);
    void resetMassData();
    [[nodiscard]] float getMass() const;
    void setMass(float value);
    [[nodiscard]] math::Vec2 getCenterOfMass() const;
    void setCenterOfMass(math::Vec2 value);
    [[nodiscard]] float getInertia() const;
    void setInertia(float value);
    [[nodiscard]] math::Vec2 getWorldCenter() const;

    // A force or torque that does not wake the body acts only while it is awake and leaves its sleep timer running, so a body that a steady push holds at rest still falls asleep, while one that wakes it starts the timer again.
    void applyForce(math::Vec2 force, std::optional<math::Vec2> point = std::nullopt, bool wake = true);
    void applyImpulse(math::Vec2 impulse, std::optional<math::Vec2> point = std::nullopt);
    void applyTorque(float torque, bool wake = true);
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
    [[nodiscard]] float getSleepThreshold() const;
    void setSleepThreshold(float value);
    [[nodiscard]] bool isEnabled() const;
    void setEnabled(bool value);

    // Lets the body pass through every one-way platform for `seconds`, and through a platform it is still inside after that until it leaves it, which drops a character through the platform it stands on and onto the next one. Throws `std::invalid_argument` for a negative time.
    void dropThrough(float seconds);

    Shape addBox(math::Vec2 size, const Shape::Options& options = {});
    Shape addCircle(float radius, const Shape::Options& options = {});
    Shape addCapsule(math::Vec2 first, math::Vec2 second, float radius, const Shape::Options& options = {});
    Shape addSegment(math::Vec2 first, math::Vec2 second, const Shape::Options& options = {});

    // Adds any simple polygon. Convex outlines with at most eight points become one shape, and other outlines are split into convex pieces of at most eight points.
    std::vector<Shape> addPolygon(std::span<const math::Vec2> points, const Shape::Options& options = {});

    // Adds a one-sided chain of segments, which suits terrain outlines because bodies slide over its joints without catching. Each segment collides on its left as seen on screen when walking from one point to the next, so a loop listed counter-clockwise on screen holds bodies inside it. A loop closes the outline and needs at least four points. An open chain needs at least two points and collides along every segment between them, because the world extends its first and last segments with the points that smooth the contacts at its ends.
    std::vector<Shape> addChain(std::span<const math::Vec2> points, bool loop, const Shape::Options& options = {});

    [[nodiscard]] std::vector<Shape> getShapes() const;

    // Returns the contacts of the shapes of the body that touch now.
    [[nodiscard]] std::vector<Contact> getContacts() const;

    // Returns the outlines of every shape in world space for drawing, as `Shape::getOutline` makes them, with the segments of each chain joined into one outline that a loop closes.
    [[nodiscard]] std::vector<Shape::Outline> getOutlines() const;
    void destroy();

    // Moves the body to another world, where it obeys that world from then on. It keeps its type, place, velocities, damping, gravity scale, flags, mass and shapes with their materials, filters, sensors, events, conveyor speeds and one-way sides, in world units, so worlds of different scales keep its size and speed. The body of this world is destroyed with its joints, which cannot cross worlds. Returns the body in the other world. Throws `std::invalid_argument` when the world is the one the body is in.
    Body2D moveToWorld(PhysicsWorld2D& target);

    [[nodiscard]] std::uint64_t getId() const noexcept {
        return id;
    }
    [[nodiscard]] PhysicsWorld2D* getWorld() const noexcept {
        return world;
    }
    [[nodiscard]] bool operator==(const Body2D& other) const noexcept {
        return worldHandle == other.worldHandle && id == other.id;
    }

  private:
    [[nodiscard]] std::uint64_t checkedId() const;
    // Applies the options that Box2D sets after a shape exists.
    [[nodiscard]] Shape finishShape(std::uint64_t shapeId, const Shape::Options& options);
    [[nodiscard]] Shape::Outline getChainOutline(std::uint64_t chainId) const;
    // Returns the points of a chain in the space of the body, as `addChain` takes them, and whether the chain is a loop.
    [[nodiscard]] std::pair<std::vector<math::Vec2>, bool> getChainPoints(std::uint64_t chainId) const;
    [[nodiscard]] static Shape::Options readShapeOptions(const Shape& shape);
    void copyShapesTo(Body2D& target) const;

    PhysicsWorld2D* world = nullptr;
    std::uint32_t worldHandle = 0;
    std::uint64_t id = 0;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::Body2D::Type> : EnumTable<haylen::physics2d::Body2D::Type> {
    static constexpr std::array<Entry, 3> kNames{{{"static", Value::Static}, {"kinematic", Value::Kinematic}, {"dynamic", Value::Dynamic}}};
};

} // namespace haylen::core
