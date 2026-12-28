#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/CharacterMotion3D.hpp"
#include "haylen/3d/physics/CollisionFilter3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ContactEvent3D.hpp"
#include "haylen/3d/physics/ContactListener3D.hpp"
#include "haylen/3d/physics/ContactPoint3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3D.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/3d/physics/TrackedVehicleMotion3D.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3D.hpp"
#include "haylen/3d/physics/WorldSettings3D.hpp"
#include "haylen/3d/physics/WorldStats3D.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The simulation of one 3D physics world, which a backend makes for `physics3d::PhysicsWorld3D`. The world checks every value before it reaches the simulation and calls it on the thread that steps the world alone, so a simulation trusts its input and needs no lock of its own.
class Simulation3D {
  public:
    // The id of a body names it while it lives and never names a body that comes after it. It is as wide as the handle of a body in the plugin contract, so the ids of a backend of a plugin cross without a table.
    using BodyId = std::uint64_t;

    // The id of a joint names it while it lives, as the id of a body does.
    using JointId = std::uint64_t;

    // The id of a soft body names it while it lives, as the id of a body does.
    using SoftBodyId = std::uint64_t;

    // The limits that a step ran into, whose contacts the step left out, which the world reports once each.
    struct StepReport {
        bool bodyPairsFull = false;
        bool contactConstraintsFull = false;
    };

    // The filter of a query, with the bodies it ignores by their ids, which the world checked.
    struct QueryFilter {
        std::uint32_t mask = ~std::uint32_t{0};
        bool sensors = false;
        std::span<const BodyId> ignored{};
    };

    // A hit of a query in the terms of `RaycastHit3D` and `ShapeHit3D`, where a cast fills the fraction along its length and an overlap fills the depth.
    struct Hit {
        BodyId body = 0;
        math::Vec3 point{};
        math::Vec3 normal{};
        float fraction = 0.0F;
        float depth = 0.0F;
        std::optional<std::uint32_t> child{};
    };

    // A force and a torque about the center of mass of a body.
    struct Forces {
        math::Vec3 force{};
        math::Vec3 torque{};
    };

    // A degree that a joint holds one of its bodies at, in the world where the bodies stand, as the solve of an articulation that the body carries takes it. A row moves `point` of the body along `direction`, or turns the body around it, against the other body, or the world, which moves `otherPoint` along `otherDirection` or turns around it as `otherTurn` says, so a gear turns both bodies around their own axes and a pulley pulls each along its rope. The directions carry the scale of each side, such as the ratio of a gear. The depth is how far the measure of the row, the motion of the body along its direction less that of the other body along its own, stands short of where the row holds it, the velocity is the one that the row drives that measure at, and the force of the row stays between its bounds in newtons or newton meters: a lock pushes both ways without a bound, a limit only pushes along its direction, and a motor or friction pushes with at most its force. A row with a spring closes its depth through the spring instead of at once, as a limit that a spring softens and a motor of position do.
    struct JointRow {
        JointId joint = 0;
        std::optional<BodyId> other{};
        bool turn = false;
        bool otherTurn = false;
        math::Vec3 point{};
        math::Vec3 otherPoint{};
        math::Vec3 direction{};
        math::Vec3 otherDirection{};
        float depth = 0.0F;
        float velocity = 0.0F;
        float lower = 0.0F;
        float upper = 0.0F;
        std::optional<Joint3D::Spring> spring{};
    };

    // Who a body belongs to.
    enum class BodyOwner : std::uint8_t {
        World,
        Character,
        Vehicle,
        Articulation,
    };

    // Which hit of a cast to return: the closest one, or any one, which stops at the first hit it finds.
    enum class Collect : std::uint8_t {
        Closest,
        Any,
    };

    // An event of a step in the terms of `ContactEvent3D`, `SensorEvent3D` and the bodies that woke or fell asleep. A sensor event names the sensor first, and an event of one body names it first.
    struct Event {
        enum class Kind : std::uint8_t {
            ContactBegin,
            ContactPersist,
            ContactEnd,
            Hit,
            SensorBegin,
            SensorEnd,
            Wake,
            Sleep,
        };

        Kind kind = Kind::ContactBegin;
        BodyId first = 0;
        BodyId second = 0;
        math::Vec3 normal{};
        float speed = 0.0F;
        float tangentImpulse = 0.0F;
        std::array<ContactPoint3D, ContactEvent3D::kMaxPoints> points{};
        std::uint8_t pointCount = 0;
    };

    // Takes part in the contacts of the simulation on the threads of its step, as `ContactListener3D` describes, which the world hands the simulation while it has listeners.
    class ContactHandler {
      public:
        ContactHandler() = default;
        virtual ~ContactHandler() = default;

        ContactHandler(const ContactHandler&) = delete;
        ContactHandler& operator=(const ContactHandler&) = delete;

        [[nodiscard]] virtual bool validate(BodyId first, BodyId second) = 0;
        virtual void adjust(const Event& contact, ContactListener3D::Settings& material) = 0;
    };

    Simulation3D() = default;
    virtual ~Simulation3D() = default;

    Simulation3D(const Simulation3D&) = delete;
    Simulation3D& operator=(const Simulation3D&) = delete;

    // Advances the world by the time in the collision steps of the settings. A step allocates nothing once the lists of its events grew past the most events of a step.
    [[nodiscard]] virtual StepReport step(float deltaSeconds) = 0;

    // The events of the last step, with those that came between the steps, such as a body that the app woke, in an order that the same steps repeat: by kind, then by bodies.
    [[nodiscard]] virtual std::span<const Event> getEvents() const noexcept = 0;

    // The handler of contacts, or none. The world changes it only between steps.
    virtual void setContactHandler(ContactHandler* handler) = 0;

    // Takes the settings that may change while the world lives: the gravity, the steps, the sleep and the tuning of contacts. The limits keep the values the simulation was made with.
    virtual void configure(const WorldSettings3D& settings) = 0;

    [[nodiscard]] virtual WorldStats3D getStats() const = 0;

    // Draws the shapes of the bodies and soft bodies, in colors that tell static, kinematic, dynamic and sleeping bodies apart, and the joints with their limits, in meters through a debug drawing of a view of 3D.
    virtual void drawDebug(const debug::DebugDrawClient& target) = 0;

    // Moves every body, soft body and character by the opposite of the offset, with the points that joints hold in the world, so the point at the offset becomes the origin, without waking a body or changing a velocity.
    virtual void shiftOrigin(math::Vec3 offset) = 0;

    // Hashes the whole state that the simulation advances bit for bit, so two runs that should match compare one number.
    [[nodiscard]] virtual std::uint64_t computeStateHash() const = 0;

    // Writes the state that `computeStateHash` covers into the bytes after what they hold, with everything else that the steps after a restore read: whether each body takes part, its type and every setting that the setters of bodies, soft bodies and joints change, such as a mass, a friction, a filter or a limit, the place and the ground of the characters, the contacts that the events follow and the bodies whose shape changed since the last step. The shapes stay out, since the world keeps them, as it keeps the options of characters.
    virtual void saveState(std::vector<std::byte>& bytes) const = 0;

    // Takes back the state of bytes that `saveState` wrote in a simulation of the same layout, once the world gave the bodies back the shapes and the characters the shapes and options that they had with that state, and returns false for bytes it cannot read to their end, after which the simulation may hold a part of them.
    [[nodiscard]] virtual bool restoreState(std::span<const std::byte> bytes) = 0;

    // Hashes which bodies, soft bodies, joints, vehicles and characters the simulation holds, so a state restores only into a simulation that holds the same.
    [[nodiscard]] virtual std::uint64_t computeLayoutHash() const = 0;

    // Makes a body of options that the world checked, whose unset internal edge removal it set, and returns its id, or nothing when the world holds `maxBodies` already.
    [[nodiscard]] virtual std::optional<BodyId> addBody(const Body3D::Options& options) = 0;
    virtual void destroyBody(BodyId id) = 0;
    [[nodiscard]] virtual bool isBodyValid(BodyId id) const noexcept = 0;

    // The owner of a body: the world, or a character, a vehicle or an articulation that made it and moves it, which the body goes with.
    [[nodiscard]] virtual BodyOwner getBodyOwner(BodyId id) const noexcept = 0;
    virtual void setBodyOwner(BodyId id, BodyOwner owner) = 0;

    // The slot of a body below `maxBodies`, which the world keeps per-body data at.
    [[nodiscard]] virtual std::size_t getBodySlot(BodyId id) const noexcept = 0;

    [[nodiscard]] virtual Body3D::Type getBodyType(BodyId id) const = 0;
    virtual void setBodyType(BodyId id, Body3D::Type value) = 0;
    [[nodiscard]] virtual Body3D::MotionQuality getMotionQuality(BodyId id) const = 0;
    virtual void setMotionQuality(BodyId id, Body3D::MotionQuality value) = 0;
    [[nodiscard]] virtual Body3D::MotionLocks getMotionLocks(BodyId id) const = 0;
    virtual void setMotionLocks(BodyId id, const Body3D::MotionLocks& value) = 0;

    [[nodiscard]] virtual Body3D::Transform getBodyTransform(BodyId id) const = 0;
    virtual void setBodyTransform(BodyId id, const Body3D::Transform& value) = 0;
    virtual void moveBody(BodyId id, const Body3D::Transform& target, float seconds) = 0;

    // Copies the transforms of the bodies into seven floats each, `x`, `y`, `z` and the `x`, `y`, `z` and `w` of the rotation, or moves the bodies to them.
    virtual void readBodyTransforms(std::span<const BodyId> ids, std::span<float> values) const = 0;
    virtual void writeBodyTransforms(std::span<const BodyId> ids, std::span<const float> values) = 0;

    [[nodiscard]] virtual math::Vec3 getBodyVector(BodyId id, Body3D::Vector which) const = 0;
    virtual void setBodyVector(BodyId id, Body3D::Vector which, math::Vec3 value) = 0;
    [[nodiscard]] virtual float getBodyValue(BodyId id, Body3D::Value which) const = 0;
    virtual void setBodyValue(BodyId id, Body3D::Value which, float value) = 0;
    [[nodiscard]] virtual bool hasBodyFlag(BodyId id, Body3D::Flag which) const = 0;
    virtual void setBodyFlag(BodyId id, Body3D::Flag which, bool value) = 0;
    [[nodiscard]] virtual Body3D::CombineRule getCombineRule(BodyId id, Body3D::Material which) const = 0;
    virtual void setCombineRule(BodyId id, Body3D::Material which, Body3D::CombineRule value) = 0;

    // Forgets the mass, inertia and center of mass that were set, so the body takes them from its shape again.
    virtual void resetMass(BodyId id) = 0;

    [[nodiscard]] virtual math::Vec3 getVelocityAt(BodyId id, math::Vec3 point) const = 0;
    // The inverse inertia of a dynamic body that the world checked, in the axes of the world as the body is turned now, with nothing on the axes that its locks hold.
    [[nodiscard]] virtual math::Mat3 getBodyInverseInertia(BodyId id) const = 0;
    // A push that does not wake acts only on an awake body and leaves its sleep timer running.
    virtual void pushBody(BodyId id, Body3D::Push which, math::Vec3 value, std::optional<math::Vec3> point, bool wake) = 0;
    [[nodiscard]] virtual math::Box3D getBodyBounds(BodyId id) const = 0;

    // Floats a dynamic body that the world checked for the next step of the time, with the gravity of the world, and tells whether any of it lies under the surface.
    virtual bool applyBuoyancy(BodyId id, const Body3D::Water& water, math::Vec3 gravity, float deltaSeconds, bool wake) = 0;

    // Takes the force and the torque about the center of mass that pushes gave a dynamic body that the world checked for the next step, and clears them, so a helper that moves the body itself applies them in their place, such as an articulation with the body that carries it.
    [[nodiscard]] virtual Forces takeBodyForces(BodyId id) = 0;

    // Lets two bodies pass through each other until the pair is removed as often as it was added, such as the links of an articulation and the body that carries it, which the articulation keeps apart itself.
    virtual void addIgnoredPair(BodyId first, BodyId second) = 0;
    virtual void removeIgnoredPair(BodyId first, BodyId second) = 0;

    // Fills `rows` with the degrees that the enabled joints of the body hold it at, in the order of the slots of the joints, so the solve of an articulation that the body carries holds them with the mass of the whole tree: every lock, limit, spring, motor and friction of every type of joint, as the world solves them.
    virtual void readJointRows(BodyId body, std::vector<JointRow>& rows) const = 0;

    // Tells the world that the solve of an articulation held the joint in this step with the force and the torque of `load`, in newtons and newton meters, so the next step of the world leaves the joint out instead of solving it a second time, and the load of the joint until the step after is that one. The loads of the articulations that hold the same joint add up.
    virtual void markJointSolved(JointId id, const Forces& load) = 0;

    [[nodiscard]] virtual Body3D::Events getBodyEvents(BodyId id) const = 0;
    virtual void setBodyEvents(BodyId id, const Body3D::Events& value) = 0;

    [[nodiscard]] virtual CollisionFilter3D getBodyFilter(BodyId id) const = 0;
    virtual void setBodyFilter(BodyId id, const CollisionFilter3D& value) = 0;

    // The shape the body took, or its own copy of a mutable compound.
    [[nodiscard]] virtual std::shared_ptr<const CollisionShape3D> getBodyShape(BodyId id) const = 0;

    // Gives the body another shape and wakes the bodies around the shape before and the new one, or only those around the box in the space of the body that holds what changed.
    virtual void setBodyShape(BodyId id, const std::shared_ptr<const CollisionShape3D>& value, const std::optional<math::Box3D>& changed) = 0;

    // The children of the own copy of a mutable compound of a body, which the world checked to be one, with an index the world checked.
    [[nodiscard]] virtual std::size_t getChildCount(BodyId id) const = 0;
    virtual std::size_t addChild(BodyId id, const CollisionShape3D::Child& child) = 0;
    virtual void removeChild(BodyId id, std::size_t index) = 0;
    virtual void setChildTransform(BodyId id, std::size_t index, const Body3D::Transform& value) = 0;

    // Makes a joint of options that the world checked, between the first body and the second one or the world, whose `joints` the world checked to be live joints of the right types. A body that is destroyed takes its joints with it.
    [[nodiscard]] virtual JointId addJoint(Joint3D::Type type, BodyId first, std::optional<BodyId> second, const Joint3D::Options& options) = 0;

    // A gear and a rack and pinion go with the first of the joints they follow.
    virtual void destroyJoint(JointId id) = 0;
    [[nodiscard]] virtual bool isJointValid(JointId id) const noexcept = 0;
    [[nodiscard]] virtual Joint3D::Type getJointType(JointId id) const = 0;
    [[nodiscard]] virtual std::pair<BodyId, std::optional<BodyId>> getJointBodies(JointId id) const = 0;
    [[nodiscard]] virtual bool isJointEnabled(JointId id) const = 0;
    virtual void setJointEnabled(JointId id, bool value) = 0;
    [[nodiscard]] virtual int getJointPriority(JointId id) const = 0;
    virtual void setJointPriority(JointId id, int value) = 0;

    // The force and torque that held the joint in the last step.
    [[nodiscard]] virtual Joint3D::Load getJointLoad(JointId id) const = 0;

    // The world checked that the joint has the value, the limits, the spring, the motor, the target or the axis, and the value itself.
    [[nodiscard]] virtual float getJointValue(JointId id, Joint3D::Value which) const = 0;
    virtual void setJointValue(JointId id, Joint3D::Value which, float value) = 0;
    virtual void setJointLimits(JointId id, float lower, float upper) = 0;
    [[nodiscard]] virtual Joint3D::Spring getLimitSpring(JointId id) const = 0;
    virtual void setLimitSpring(JointId id, const Joint3D::Spring& value) = 0;
    [[nodiscard]] virtual Joint3D::Motor getJointMotor(JointId id, Joint3D::MotorSlot slot) const = 0;
    virtual void setJointMotor(JointId id, Joint3D::MotorSlot slot, const Joint3D::Motor& value) = 0;
    [[nodiscard]] virtual math::Quat getTargetRotation(JointId id) const = 0;
    virtual void setTargetRotation(JointId id, const math::Quat& value) = 0;
    [[nodiscard]] virtual math::Vec3 getTargetAngularVelocity(JointId id) const = 0;
    virtual void setTargetAngularVelocity(JointId id, math::Vec3 value) = 0;
    [[nodiscard]] virtual Joint3D::AxisSettings getJointAxis(JointId id, Joint3D::Axis axis) const = 0;
    virtual void setJointAxis(JointId id, Joint3D::Axis axis, const Joint3D::AxisSettings& value) = 0;

    // Makes the motion of a character of options that the character checked, which collides with the bodies whose category its mask takes and with the other characters of the simulation.
    [[nodiscard]] virtual std::unique_ptr<CharacterMotion3D> createCharacter(const Character3D::Options& options) = 0;

    // Makes the motion of a rigid character of options that the character checked, a dynamic body of the simulation with its rotation locked.
    [[nodiscard]] virtual std::unique_ptr<RigidCharacterMotion3D> createRigidCharacter(const RigidCharacter3D::Options& options) = 0;

    // Makes the motion of a wheeled vehicle of options that the vehicle checked on the chassis, a dynamic body of the simulation, which then belongs to the vehicle. The world destroys the chassis once the motion is gone.
    [[nodiscard]] virtual std::unique_ptr<WheeledVehicleMotion3D> createWheeledVehicle(BodyId chassis, const WheeledVehicle3D::Options& options) = 0;

    // Makes the motion of a tracked vehicle of options that the vehicle checked on the chassis, as `createWheeledVehicle` does.
    [[nodiscard]] virtual std::unique_ptr<TrackedVehicleMotion3D> createTrackedVehicle(BodyId chassis, const TrackedVehicle3D::Options& options) = 0;

    // Makes a soft body of options that the world checked and returns its id, or nothing when the world holds `maxBodies` bodies already. A soft body never reaches the queries, the events or the contact handler of the simulation.
    [[nodiscard]] virtual std::optional<SoftBodyId> addSoftBody(const SoftBody3D::Options& options) = 0;
    virtual void destroySoftBody(SoftBodyId id) = 0;
    [[nodiscard]] virtual bool isSoftBodyValid(SoftBodyId id) const noexcept = 0;
    [[nodiscard]] virtual std::shared_ptr<const SoftBodyShape3D> getSoftBodyShape(SoftBodyId id) const = 0;
    [[nodiscard]] virtual math::Box3D getSoftBodyBounds(SoftBodyId id) const = 0;
    [[nodiscard]] virtual bool isSoftBodyAwake(SoftBodyId id) const = 0;
    virtual void setSoftBodyAwake(SoftBodyId id, bool value) = 0;
    [[nodiscard]] virtual int getSoftBodyIterations(SoftBodyId id) const = 0;
    virtual void setSoftBodyIterations(SoftBodyId id, int value) = 0;
    [[nodiscard]] virtual float getSoftBodyValue(SoftBodyId id, SoftBody3D::Value which) const = 0;
    virtual void setSoftBodyValue(SoftBodyId id, SoftBody3D::Value which, float value) = 0;
    [[nodiscard]] virtual CollisionFilter3D getSoftBodyFilter(SoftBodyId id) const = 0;
    virtual void setSoftBodyFilter(SoftBodyId id, const CollisionFilter3D& value) = 0;

    // Copies three floats of each vertex into values that the world checked to hold them, and gives the vertices their velocities.
    virtual void readSoftBodyVertices(SoftBodyId id, SoftBody3D::VertexData which, std::span<float> values) const = 0;
    virtual void writeSoftBodyVelocities(SoftBodyId id, std::span<const float> values) = 0;

    // A vertex that the world checked. A pinned vertex stops, and one that stops being pinned takes its share of the mass of the template.
    [[nodiscard]] virtual bool isSoftBodyVertexPinned(SoftBodyId id, std::uint32_t vertex) const = 0;
    virtual void setSoftBodyVertexPinned(SoftBodyId id, std::uint32_t vertex, bool value) = 0;

    // Gives a pinned vertex the velocity that takes it to the target in the seconds.
    virtual void moveSoftBodyVertex(SoftBodyId id, std::uint32_t vertex, math::Vec3 target, float seconds) = 0;

    // Drags the faces of an awake soft body toward the velocity of the air for the next step of the time, each by the part of its area that faces the air: by the share `drag` of the difference each second as an acceleration, or as a force of `drag` newtons for each square meter and each meter per second of the difference.
    virtual void blowSoftBody(SoftBodyId id, math::Vec3 air, float drag, bool acceleration, float deltaSeconds) = 0;

    // Skins the vertices of the soft body by the matrices of the joints in the world, as many as the template has joints.
    virtual void skinSoftBody(SoftBodyId id, std::span<const math::Mat4> matrices, bool hard) = 0;

    // Fills `ids` with the soft bodies whose bounds overlap the box and whose category the mask takes.
    virtual void collectSoftBodies(const math::Box3D& box, std::uint32_t mask, std::vector<SoftBodyId>& ids) const = 0;

    // Fills `ids` with the bodies that are awake, in the storage it holds, so a world that keeps the vector allocates nothing once it grew.
    virtual void collectActiveBodies(std::vector<BodyId>& ids) const = 0;

    // Fills `ids` with every rigid body of the simulation, and every joint, in the order of their slots, which two simulations that made the same bodies and joints in the same order share.
    virtual void collectBodies(std::vector<BodyId>& ids) const = 0;
    virtual void collectJoints(std::vector<JointId>& ids) const = 0;

    // The box that holds every body in the simulation, which is empty without bodies, so a ray without end needs to reach no farther than it.
    [[nodiscard]] virtual math::Box3D getBounds() const = 0;

    // The queries of the world, whose rays, shapes, transforms, motions and areas the world checked: rays of a finite length, solid shapes of this backend, and values within a million meters of the origin. Queries never change the simulation and allocate nothing beyond the vectors they fill, which they clear first, so the threads of a batch run them side by side while nothing changes the simulation. Every list of hits comes sorted from the start of its cast.
    [[nodiscard]] virtual std::optional<Hit> castRay(const math::Ray3D& ray, Collect collect, const QueryFilter& filter) const = 0;
    virtual void castRayAll(const math::Ray3D& ray, const QueryFilter& filter, std::vector<Hit>& hits) const = 0;
    [[nodiscard]] virtual std::optional<Hit> castShape(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, Collect collect, const QueryFilter& filter) const = 0;
    virtual void castShapeAll(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, const QueryFilter& filter, std::vector<Hit>& hits) const = 0;

    // Fills `hits` with every part of a body that the shape overlaps where it stands, with the depth of each overlap.
    virtual void collideShape(const CollisionShape3D& shape, const Body3D::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const = 0;

    // Fills `hits` with the points where the shape touches the parts of the bodies near it, as the contacts of bodies take them: the faces that touch give up to four points for each part, each with the normal of the pair and its own depth, which is below zero for a point within the speculative distance of the backend that does not touch yet. The points come sorted by body, part and place, so a solver meets them in one order on every machine.
    virtual void collideContacts(const CollisionShape3D& shape, const Body3D::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const = 0;

    // The queries of a point and a sphere fill `bodies` with the bodies whose shape holds the point or overlaps the sphere, each once, and the query of a box with the bodies whose bounds overlap the box, which the broad phase alone answers.
    virtual void queryPoint(math::Vec3 point, const QueryFilter& filter, std::vector<BodyId>& bodies) const = 0;
    virtual void querySphere(const math::Sphere3D& sphere, const QueryFilter& filter, std::vector<BodyId>& bodies) const = 0;
    virtual void queryBox(const math::Box3D& box, const QueryFilter& filter, std::vector<BodyId>& bodies) const = 0;
};

} // namespace haylen::physics3d
