#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/CharacterMotion2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/2d/physics/ContactPoint2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/PhysicsMaterial2D.hpp"
#include "haylen/2d/physics/WorldSettings2D.hpp"
#include "haylen/2d/physics/WorldStats2D.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The simulation of one 2D physics world, which a backend makes for `PhysicsWorld2D`, in the world units of the settings of the world. The world checks every value before it reaches the simulation and calls it on the thread that steps the world, so a simulation trusts its input and needs no lock of its own. The casts of rays, `findBodies` and `castLine` only read the simulation, so the threads of a batch of rays and of the senses run them side by side while nothing changes the simulation, and the other queries reuse storage of the simulation on the thread that steps the world.
class Simulation2D {
  public:
    // The id of a body or of a joint names it while it lives and is never 0, so 0 names no body, and the id of a destroyed body never names a body that comes after it.
    using BodyId = std::uint64_t;
    using JointId = std::uint64_t;

    // The id of a part of a body: one piece of its shape, such as a circle, a convex piece of a polygon or one segment of a chain.
    using PartId = std::uint64_t;

    // A part of a polygon holds at most this many corners, so a polygon is made of convex pieces of no more corners.
    static constexpr std::size_t kMaxPolygonPoints = 8;

    // The shape of a body with the material, filter, sensor flag and events that every part of it shares unless a child of a compound gives its own.
    struct BodyShape {
        std::shared_ptr<const CollisionShape2D> shape{};
        PhysicsMaterial2D material;
        CollisionFilter2D filter;
        bool sensor = false;
        Body2D::Events events;

        [[nodiscard]] friend bool operator==(const BodyShape&, const BodyShape&) noexcept = default;
    };

    // The values of a body, which the world reads and sets.
    enum class BodyValue : std::uint8_t {
        AngularVelocity,
        LinearDamping,
        AngularDamping,
        GravityScale,
        ContinuousThreshold,
        SleepVelocity,
    };

    // The vectors of a body, of which the world sets only the linear velocity, since the world center follows the position and the center of mass.
    enum class BodyVector : std::uint8_t {
        LinearVelocity,
        WorldCenter,
    };

    enum class BodyFlag : std::uint8_t {
        Bullet,
        Awake,
        SleepEnabled,
        Enabled,
    };

    // A push that lasts the next step, or one that changes the velocity at once.
    enum class Push : std::uint8_t {
        Force,
        Impulse,
    };

    // The values of a joint in world units, which the world checked the joint to have. A break force or torque that is infinite never breaks the joint. The world sets only the break limits, the rest length and the angular offset.
    enum class JointValue : std::uint8_t {
        LinearSeparation,
        AngularSeparation,
        BreakForce,
        BreakTorque,
        Angle,
        Position,
        Length,
        Lower,
        Upper,
        RestLength,
        MotorForce,
        MotorTorque,
        AngularOffset,
    };

    // The points and vectors of a joint in world units. The world sets only the target of a target joint and the linear offset of a motor joint.
    enum class JointVector : std::uint8_t {
        Point,
        SecondPoint,
        Target,
        LinearOffset,
    };

    // The events of the last step that the world reads.
    enum class Event : std::uint8_t {
        ContactBegin,
        ContactPersist,
        ContactEnd,
        ContactHit,
        SensorBegin,
        SensorEnd,
        BodyWake,
        BodySleep,
    };

    // A contact in the terms of `ContactEvent2D`, with the ids of its bodies, which are 0 for a part that is gone. An event of a sensor names the sensor first and the visitor second, without points, and an event of one body names it first.
    struct Contact {
        BodyId first = 0;
        BodyId second = 0;
        std::optional<std::uint32_t> firstShape{};
        std::optional<std::uint32_t> secondShape{};
        math::Vec2 normal{};
        float speed = 0.0F;
        std::array<ContactPoint2D, ContactEvent2D::kMaxPoints> points{};
        std::size_t pointCount = 0;
    };

    // A joint that the last step destroyed because its load passed its break limits, with its bodies, where a joint to the world has no second body, and the load that it held at the end of the step.
    struct Break {
        JointId joint = 0;
        BodyId first = 0;
        std::optional<BodyId> second{};
        Joint2D::Load load{};
    };

    // A body that the last step moved, with the transform it ended at.
    struct Move {
        BodyId body = 0;
        Body2D::Transform transform{};
    };

    // The filter of a query, with the bodies it ignores by their ids, which the world checked.
    struct QueryFilter {
        std::uint32_t mask = ~std::uint32_t{0};
        bool sensors = false;
        std::span<const BodyId> ignored{};
    };

    // A hit of a cast, how far along the cast it lies, and the index of the child of a compound that it hit.
    struct Hit {
        BodyId body = 0;
        std::optional<std::uint32_t> shape{};
        math::Vec2 point{};
        math::Vec2 normal{};
        float distance = 0.0F;
    };

    // Which hit of a cast to return: the closest one, or any one, which stops at the first hit it finds.
    enum class Collect : std::uint8_t {
        Closest,
        Any,
    };

    // A body near a point that the senses found, with the middle of its bounds and the category of its part that the query found.
    struct Nearby {
        BodyId body = 0;
        math::Vec2 point{};
        std::uint32_t category = 0;
    };

    // Whether the points of a part are in the space of its body or in the world.
    enum class Space : std::uint8_t {
        Body,
        World,
    };

    // A part of a body: the center of a circle, the two centers of a capsule, the ends of a segment or of a segment of a chain, or the corners of a convex polygon with the normals of its sides, and its radius, which rounds the corners of a polygon too. The bounds are always in the world.
    struct Part {
        enum class Kind : std::uint8_t {
            Circle,
            Capsule,
            Segment,
            Polygon,
            ChainSegment,
        };

        PartId id = 0;
        BodyId body = 0;
        Kind kind = Kind::Circle;
        std::array<math::Vec2, kMaxPolygonPoints> points{};
        std::array<math::Vec2, kMaxPolygonPoints> normals{};
        std::size_t pointCount = 0;
        float radius = 0.0F;
        std::optional<std::uint32_t> shape{};
        CollisionFilter2D filter{};
        bool sensor = false;
        math::Rect2D bounds{};
    };

    // Takes part in the contacts of the simulation on the threads of its step, as `ContactListener2D` describes, which the world hands the simulation while it has listeners.
    class ContactHandler {
      public:
        ContactHandler() = default;
        virtual ~ContactHandler() = default;

        ContactHandler(const ContactHandler&) = delete;
        ContactHandler& operator=(const ContactHandler&) = delete;

        [[nodiscard]] virtual bool validate(BodyId first, BodyId second) = 0;
        virtual void adjust(const Contact& contact, ContactListener2D::Settings& material) = 0;
    };

    Simulation2D() = default;
    virtual ~Simulation2D() = default;

    Simulation2D(const Simulation2D&) = delete;
    Simulation2D& operator=(const Simulation2D&) = delete;

    // Releases the bodies that drop through one-way platforms once their time ends, advances the world by the time in the sub-steps of the settings and destroys the joints whose load passed their break limits.
    virtual void step(float deltaSeconds) = 0;

    // Fills `contacts` with the events of a kind of the last step, after clearing it.
    virtual void readEvents(Event kind, std::vector<Contact>& contacts) const = 0;
    [[nodiscard]] virtual std::span<const Break> getJointBreaks() const noexcept = 0;

    // Fills `moves` with the bodies that the last step moved, after clearing it.
    virtual void readMoves(std::vector<Move>& moves) const = 0;

    // The handler of contacts, or none. The world changes it only between steps.
    virtual void setContactHandler(ContactHandler* handler) = 0;

    // Takes the settings that may change while the world lives: the gravity, the sub-steps, continuous collision, sleep, the speed limit, the tuning of contacts and the thresholds of bounces and hits. An unset speed keeps the value the simulation runs with. Turning sleep off wakes every body, and the other changes wake none.
    virtual void configure(const WorldSettings2D& settings) = 0;

    // The settings the simulation runs with, where each unset speed of the settings it was made with holds the value the backend chose.
    [[nodiscard]] virtual WorldSettings2D getSettings() const = 0;

    virtual void wakeAll() = 0;

    [[nodiscard]] virtual WorldStats2D getStats() const = 0;
    [[nodiscard]] virtual std::size_t getActiveBodyCount() const = 0;

    // Draws the shapes, joints and contacts in world units through a debug drawing.
    virtual void drawDebug(const debug::DebugDrawClient& target) const = 0;

    // Hashes the whole state of the simulation bit for bit, in the units the backend holds it in and in an order that the same steps always give: the transforms, velocities and sleep of every body, the time it still drops through one-way platforms and the loads of every joint. The hash names bodies and joints by ids that leave out the world, so two simulations built in the same order hash alike.
    [[nodiscard]] virtual std::uint64_t computeStateHash() const = 0;

    // Lists the bodies in the order of their ids, which two simulations built in the same order share.
    virtual void collectBodies(std::vector<BodyId>& bodies) const = 0;

    // Writes everything that the next step reads into the bytes after what they hold: every body with its transform, velocities, sleep timer, island and every setting that the setters of bodies change, every part and contact with the impulses that warm the solver, every joint with its impulses and settings, the settings of the simulation and what it keeps of its own, such as the time left of the bodies that drop through one-way platforms. The shapes of the bodies with their materials, filters, sensor flags and events stay out, since the world keeps them.
    virtual void saveState(std::vector<std::byte>& bytes) const = 0;

    // Takes back the state of bytes that `saveState` wrote in a simulation of the same layout, once the world gave the bodies back the shapes that they had with that state through `setBodyShape`, so the steps after it run as they ran after the save, bit for bit. Returns false for bytes it cannot read to their end, after which the simulation may hold a part of them.
    [[nodiscard]] virtual bool restoreState(std::span<const std::byte> bytes) = 0;

    // Hashes which bodies and joints the simulation holds, with its scale, so a state restores only into a simulation that holds the same. The target joints stay out, since hands make and drop them while they play, so a restore brings the ones of the state back and ends the later ones.
    [[nodiscard]] virtual std::uint64_t computeLayoutHash() const = 0;

    // Makes a body of options that the world checked with its shape. Throws `std::invalid_argument` with a sentence that says what to change when the simulation cannot build a part of the shape at its scale, and leaves no body behind.
    [[nodiscard]] virtual BodyId addBody(const Body2D::Options& options) = 0;

    // Destroys a body with its joints.
    virtual void destroyBody(BodyId id) = 0;
    [[nodiscard]] virtual bool isBodyValid(BodyId id) const noexcept = 0;

    // The place of a body below the count of bodies that the simulation ever held at once, which the world keeps per-body data at.
    [[nodiscard]] virtual std::size_t getBodySlot(BodyId id) const noexcept = 0;

    [[nodiscard]] virtual Body2D::Type getBodyType(BodyId id) const = 0;
    virtual void setBodyType(BodyId id, Body2D::Type value) = 0;
    [[nodiscard]] virtual Body2D::Transform getBodyTransform(BodyId id) const = 0;
    virtual void setBodyTransform(BodyId id, const Body2D::Transform& value) = 0;

    // Gives the body the velocities that bring it to the target in the time, as `Body2D::moveTo` describes.
    virtual void moveBody(BodyId id, const Body2D::Transform& target, float seconds) = 0;

    [[nodiscard]] virtual math::Vec2 getBodyVector(BodyId id, BodyVector which) const = 0;
    virtual void setBodyLinearVelocity(BodyId id, math::Vec2 value) = 0;
    [[nodiscard]] virtual float getBodyValue(BodyId id, BodyValue which) const = 0;
    virtual void setBodyValue(BodyId id, BodyValue which, float value) = 0;
    [[nodiscard]] virtual bool hasBodyFlag(BodyId id, BodyFlag which) const = 0;
    virtual void setBodyFlag(BodyId id, BodyFlag which, bool value) = 0;

    // Tells whether the body was made with fast rotation, which only `addBody` sets.
    [[nodiscard]] virtual bool hasFastRotation(BodyId id) const = 0;
    [[nodiscard]] virtual Body2D::MotionLocks getMotionLocks(BodyId id) const = 0;
    virtual void setMotionLocks(BodyId id, const Body2D::MotionLocks& value) = 0;
    [[nodiscard]] virtual Body2D::MassData getMassData(BodyId id) const = 0;
    virtual void setMassData(BodyId id, const Body2D::MassData& value) = 0;

    // Takes the mass, the center of mass and the inertia from the parts of the body again.
    virtual void resetMass(BodyId id) = 0;

    [[nodiscard]] virtual math::Vec2 getVelocityAt(BodyId id, math::Vec2 point) const = 0;

    // Applies a force or an impulse at a point in the world, or at the center of mass without one. A push that does not wake acts only on an awake body and leaves its sleep timer running.
    virtual void pushBody(BodyId id, Push which, math::Vec2 value, std::optional<math::Vec2> point, bool wake) = 0;
    virtual void turnBody(BodyId id, Push which, float value, bool wake) = 0;

    // Lets the body pass through every one-way platform for the time and wakes it, and through a platform it is still inside after that until it leaves it.
    virtual void setDroppingThrough(BodyId id, float seconds) = 0;
    [[nodiscard]] virtual bool isDroppingThrough(BodyId id) const = 0;

    [[nodiscard]] virtual const BodyShape& getBodyShape(BodyId id) const = 0;

    // Builds the parts of a new shape or sensor flag again, which give the body the mass of their density and area, or gives the parts it has a new material, filter or events. Throws `std::invalid_argument` as `addBody` does, and leaves the body with the shape it had.
    virtual void setBodyShape(BodyId id, const BodyShape& value) = 0;

    // Takes the compound of the body with one more child at its end, building only the parts of that child, so the contacts of the other children go on. Throws `std::invalid_argument` as `addBody` does, and leaves the body with the shape it had.
    virtual void addChild(BodyId id, const std::shared_ptr<const CollisionShape2D>& compound) = 0;

    // Takes the compound of the body without the child at the index, destroying only its parts, so the contacts of the other children go on.
    virtual void removeChild(BodyId id, const std::shared_ptr<const CollisionShape2D>& compound, std::size_t index) = 0;

    // Fills `bodies` with the bodies inside the sensor parts of the body now, each once, after clearing it.
    virtual void collectOverlaps(BodyId id, std::vector<BodyId>& bodies) const = 0;

    [[nodiscard]] virtual math::Rect2D getBodyBounds(BodyId id) const = 0;

    // Fills `contacts` with the contacts of the parts of the body that touch now, each read from the body, which comes first, after clearing it.
    virtual void readBodyContacts(BodyId id, std::vector<Contact>& contacts) const = 0;

    // Tells whether a part of the body touches another body now.
    [[nodiscard]] virtual bool isTouching(BodyId id) const = 0;

    [[nodiscard]] virtual std::vector<Body2D::Outline> getBodyOutlines(BodyId id) const = 0;

    // Fills `parts` with the parts of a body, or with the parts of every body whose bounds overlap the rectangle, sensors and every category included, after clearing it.
    virtual void readParts(BodyId id, Space space, std::vector<Part>& parts) const = 0;
    virtual void overlapParts(const math::Rect2D& rect, Space space, std::vector<Part>& parts) const = 0;

    // Pushes a circle, capsule or polygon part with the air that passes it, by the size it shows that air, and turns the lift of the push across the wind, as `ForceField2D` blows.
    virtual void applyWind(PartId id, math::Vec2 wind, float drag, float lift, bool wake) = 0;

    // The point of the solid parts of the body closest to the point, which is the point itself inside a part, or nothing for a body without solid parts.
    [[nodiscard]] virtual std::optional<math::Vec2> getClosestPoint(BodyId id, math::Vec2 point) const = 0;

    // Tells whether a convex polygon of at most `kMaxPolygonPoints` corners is wide enough to make a part of a body at the scale of the world.
    [[nodiscard]] virtual bool isSolidPolygon(std::span<const math::Vec2> points) const = 0;

    [[nodiscard]] virtual math::Vec2 toWorldPoint(BodyId id, math::Vec2 local) const = 0;
    [[nodiscard]] virtual math::Vec2 toLocalPoint(BodyId id, math::Vec2 point) const = 0;
    [[nodiscard]] virtual math::Vec2 toWorldVector(BodyId id, math::Vec2 local) const = 0;

    // Makes a joint of options that the world checked between two bodies of the simulation, or between a body and the world without a second one, as `PhysicsWorld2D::addJoint` describes. Throws `std::invalid_argument` with a sentence that says what to change for a joint that the simulation cannot hold at its scale.
    [[nodiscard]] virtual JointId addJoint(Joint2D::Type type, BodyId first, std::optional<BodyId> second, const Joint2D::Options& options) = 0;
    virtual void destroyJoint(JointId id) = 0;
    [[nodiscard]] virtual bool isJointValid(JointId id) const noexcept = 0;
    [[nodiscard]] virtual Joint2D::Type getJointType(JointId id) const = 0;
    // The first body of the joint and its second one, which a joint to the world lacks.
    [[nodiscard]] virtual std::pair<BodyId, std::optional<BodyId>> getJointBodies(JointId id) const = 0;
    [[nodiscard]] virtual bool isJointEnabled(JointId id) const = 0;

    // Fills `joints` with the joints of a body, after clearing it.
    virtual void collectBodyJoints(BodyId id, std::vector<JointId>& joints) const = 0;

    // Every setter wakes the bodies of the joint.
    virtual void setJointEnabled(JointId id, bool value) = 0;
    [[nodiscard]] virtual float getJointValue(JointId id, JointValue which) const = 0;
    virtual void setJointValue(JointId id, JointValue which, float value) = 0;
    [[nodiscard]] virtual math::Vec2 getJointVector(JointId id, JointVector which) const = 0;
    virtual void setJointVector(JointId id, JointVector which, math::Vec2 value) = 0;
    [[nodiscard]] virtual Joint2D::Load getJointLoad(JointId id) const = 0;
    [[nodiscard]] virtual Joint2D::Spring getConstraintSpring(JointId id) const = 0;
    virtual void setConstraintSpring(JointId id, const Joint2D::Spring& value) = 0;
    [[nodiscard]] virtual Joint2D::Spring getJointSpring(JointId id) const = 0;
    virtual void setJointSpring(JointId id, const Joint2D::Spring& value) = 0;
    [[nodiscard]] virtual Joint2D::Motor getJointMotor(JointId id) const = 0;
    virtual void setJointMotor(JointId id, const Joint2D::Motor& value) = 0;

    // Sets the limits of the joint and turns them on.
    virtual void setJointLimits(JointId id, float lower, float upper) = 0;

    // Makes the motion of a character of options that the character checked around its kinematic body.
    [[nodiscard]] virtual std::unique_ptr<CharacterMotion2D> createCharacter(BodyId body, const Character2D::Options& options) = 0;

    // The queries of the world, whose rays, shapes, transforms, motions and areas the world checked. A ray reaches its length, which is finite and positive, never hits a part it starts inside, and reports how far along it its hit lies. A shape cast hits what it overlaps where it starts at the distance 0 with a zero normal. The casts that fill a list fill it with every hit in no order, after clearing it.
    [[nodiscard]] virtual std::optional<Hit> castRay(const math::Ray2D& ray, Collect collect, const QueryFilter& filter) const = 0;
    virtual void castRayAll(const math::Ray2D& ray, const QueryFilter& filter, std::vector<Hit>& hits) const = 0;
    [[nodiscard]] virtual std::optional<Hit> castShape(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, Collect collect, const QueryFilter& filter) const = 0;
    virtual void castShapeAll(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const QueryFilter& filter, std::vector<Hit>& hits) const = 0;

    // The queries of areas fill `bodies` with each body once, in the order of their first part that the query found, after clearing it, as `PhysicsWorld2D` describes them.
    virtual void overlapShape(const CollisionShape2D& shape, const Body2D::Transform& transform, const QueryFilter& filter, std::vector<BodyId>& bodies) const = 0;
    virtual void queryPoint(math::Vec2 point, const QueryFilter& filter, std::vector<BodyId>& bodies) const = 0;
    virtual void queryCircle(const math::Circle2D& circle, const QueryFilter& filter, std::vector<BodyId>& bodies) const = 0;
    virtual void queryRect(const math::Rect2D& rect, const QueryFilter& filter, std::vector<BodyId>& bodies) const = 0;
    virtual void pick(math::Vec2 point, float radius, const QueryFilter& filter, std::vector<BodyId>& bodies) const = 0;

    // Fills `found` with each body other than `self` that has a part whose category shares a bit with the mask and whose bounds reach within `reach` of the center, after clearing it.
    virtual void findBodies(math::Vec2 center, float reach, std::uint32_t mask, BodyId self, std::vector<Nearby>& found) const = 0;

    // Returns the body of the first part on the line from `from` to `to` whose category shares a bit with the mask, other than the parts of the two bodies it skips, or nothing.
    [[nodiscard]] virtual std::optional<BodyId> castLine(math::Vec2 from, math::Vec2 to, std::uint32_t mask, BodyId skipped, BodyId alsoSkipped) const = 0;

    // The category of the first part of a body, or 0 for a body without parts.
    [[nodiscard]] virtual std::uint32_t getBodyCategory(BodyId id) const = 0;
};

} // namespace haylen::physics2d
