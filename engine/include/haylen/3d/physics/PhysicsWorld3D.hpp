#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/ContactEvent3D.hpp"
#include "haylen/3d/physics/ContactListener3D.hpp"
#include "haylen/3d/physics/ContactRules3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsCapabilities3D.hpp"
#include "haylen/3d/physics/PhysicsQueryFilter3D.hpp"
#include "haylen/3d/physics/RayBatch3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/3d/physics/SensorEvent3D.hpp"
#include "haylen/3d/physics/ShapeHit3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/WorldSettings3D.hpp"
#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/3d/physics/WorldStats3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics3d {

class Articulation3D;
class ArticulationIslands3D;
class Character3D;
class Ragdoll3D;
class RigidCharacter3D;
class TrackedVehicle3D;
class WheeledVehicle3D;
class WorldHelper3D;

// A 3D physics world in meters, which the backend it was made with simulates. The world checks every value it receives, so each backend keeps the same contract, and reports once each limit that a step runs into.
class PhysicsWorld3D final {
  public:
    // The state that `save` writes, so a `core::StatePart` of the world keeps it by step for the snapshots of a simulation.
    using State = WorldState3D;

    // Hooks run before the backend advances, where forces apply, or after it, where the new positions are known.
    enum class StepPhase : std::uint8_t {
        Before,
        After,
    };

    using StepHook = std::function<void(float deltaSeconds)>;
    using OriginHook = std::function<void(math::Vec3 offset)>;

    // A joint that the last step removed because its force or torque passed its break limit, with the bodies it held and its load in that step. Each break is recorded once, by the step that breaks the joint.
    struct JointBreak {
        Joint3D joint;
        Body3D first;
        std::optional<Body3D> second;
        Joint3D::Load load;
    };

    // The floats that `readTransforms` and `writeTransforms` hold for each body: the position and the rotation.
    static constexpr std::size_t kTransformFloats = 7;

    // The world keeps its backend alive. Throws `std::invalid_argument` without a backend, for settings out of their range and for more than one thread without a job system, `std::runtime_error` when the process holds as many live worlds as `WorldSlots3D` keeps, and passes on the `std::runtime_error` of a backend that the device cannot run.
    PhysicsWorld3D(const WorldSettings3D& initial, std::shared_ptr<Backend3D> source, core::JobSystem* jobSystem = nullptr);
    ~PhysicsWorld3D();

    PhysicsWorld3D(const PhysicsWorld3D&) = delete;
    PhysicsWorld3D& operator=(const PhysicsWorld3D&) = delete;

    static void describe(core::TypeBuilder<PhysicsWorld3D>& type);

    // Ends the simulation at once with every body and hook it holds, before the last owner lets the object go. Every handle of the world turns invalid, and every later call that needs the simulation throws `std::logic_error`. Destroying a destroyed world does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isDestroyed() const noexcept {
        return simulation == nullptr;
    }

    // Makes a body with a shape of the backend of the world. A dynamic body needs a solid shape, a plane suits static and kinematic bodies alone, and every body keeps at least one axis free. Throws `std::invalid_argument` with a sentence that names the option for a value that is not finite or out of its range, and `std::length_error` when the world holds `maxBodies` already.
    Body3D addBody(const Body3D::Options& options);

    // Makes a joint between the first body and the second one, or the world without a second, with the options that `Joint3D::Options` describes. Throws `std::invalid_argument` with a sentence that names the option for a value that is not finite or out of its range, for bodies of another world, for one body twice, for a path, a gear, a rack and pinion or a pulley without a second body, and for the joints of a gear or a rack and pinion that are not live hinges or sliders of this world.
    Joint3D addJoint(Joint3D::Type type, const Body3D& first, const std::optional<Body3D>& second, const Joint3D::Options& options = {});

    // Makes a soft body of a template of the backend of the world. Throws `std::invalid_argument` as `SoftBody3D::Options::validate` does, and `std::length_error` when the world holds `maxBodies` bodies already, rigid and soft together.
    SoftBody3D addSoftBody(const SoftBody3D::Options& options);

    // Fills `softBodies` with the soft bodies whose bounds overlap the box and whose category the mask takes, which helpers such as wind act on. It clears the list first and allocates nothing once it grew.
    void querySoftBodies(const math::Box3D& box, std::vector<SoftBody3D>& softBodies, std::uint32_t mask = ~std::uint32_t{0});

    // The joints that the last step broke.
    [[nodiscard]] const std::vector<JointBreak>& getJointBreaks() const noexcept {
        return jointBreaks;
    }

    // The events of the last step, which the switches of `Body3D::Events` ask for, in an order that the same steps repeat. Those of the bodies that woke or fell asleep also hold the changes since the step before, such as a body that the app woke. They stay until the next step, and a body of an event may be gone, such as the body of a contact that ended because it was removed.
    [[nodiscard]] const std::vector<ContactEvent3D>& getContactBegins() const noexcept {
        return contactBegins;
    }
    [[nodiscard]] const std::vector<ContactEvent3D>& getContactPersists() const noexcept {
        return contactPersists;
    }
    [[nodiscard]] const std::vector<ContactEvent3D>& getContactEnds() const noexcept {
        return contactEnds;
    }
    [[nodiscard]] const std::vector<ContactEvent3D>& getContactHits() const noexcept {
        return contactHits;
    }
    [[nodiscard]] const std::vector<SensorEvent3D>& getSensorBegins() const noexcept {
        return sensorBegins;
    }
    [[nodiscard]] const std::vector<SensorEvent3D>& getSensorEnds() const noexcept {
        return sensorEnds;
    }
    [[nodiscard]] const std::vector<Body3D>& getWokenBodies() const noexcept {
        return wokenBodies;
    }
    [[nodiscard]] const std::vector<Body3D>& getSleepingBodies() const noexcept {
        return sleepingBodies;
    }

    // Adds a listener that takes part in every contact of the world on the threads of its steps, as `ContactListener3D` describes, until it is removed or the world is destroyed. The listener must outlive its place in the world. Adding a listener twice or removing one that the world does not hold does nothing.
    void addContactListener(ContactListener3D& listener);
    void removeContactListener(ContactListener3D& listener);

    // Replaces the contact rules of the world, which act on every contact from the next step on, as `ContactRules3D` describes. Throws as `ContactRules3D::validate` does, and `std::logic_error` once the world is destroyed.
    void setContactRules(ContactRules3D value);
    [[nodiscard]] const ContactRules3D& getContactRules() const noexcept {
        return contactRules;
    }

    // Throws `std::invalid_argument` for a time of a step that is negative or not a number.
    static void checkStepTime(float deltaSeconds);

    // Runs the hooks before the step, solves the articulations, advances the world, breaks the joints loaded past their limits, records the transforms of the bodies that moved when the world interpolates and runs the hooks after the step. Throws `std::invalid_argument` for a negative time or one that is not a number.
    void step(float deltaSeconds);

    // Adds a helper whose own state joins the saved states, the layout and the state hash of the world, as `WorldHelper3D` describes, until it is removed. The helper must outlive its place in the world. Adding a helper twice or removing one that the world does not hold does nothing. Throws `std::logic_error` once the world is destroyed.
    void addHelper(WorldHelper3D& helper);
    void removeHelper(WorldHelper3D& helper) noexcept;

    // Adds a function that runs at the given phase of every step until its connection or its owner ends or the world is destroyed, which is how helpers act on the world in C++. A hook may add and remove hooks, and may destroy the world, which ends the step: each phase runs the hooks it had when it began, except those that ended since. Throws `std::invalid_argument` without a function and `std::logic_error` once the world is destroyed.
    core::Connection addStepHook(StepPhase phase, StepHook hook, core::Lifetime owner = {});

    // Adds a function that runs once when the world ends, before its simulation goes, which is how a helper that holds a part of the simulation, such as the motion of a vehicle or a character, lets go of it, so the helper turns invalid with its world instead of reaching into a simulation that is gone. A function may disconnect other functions, which then never run, and a function added while the world ends runs after them. A function must not let an exception escape, since the end of a world cannot fail. Throws `std::invalid_argument` without a function and `std::logic_error` once the world is destroyed.
    core::Connection addDestroyHook(std::function<void()> hook, core::Lifetime owner = {});

    // Moves the origin of the world to the point at the offset: every body, soft body, character and joint moves by the opposite of the offset without waking or changing its velocity, the transforms that interpolation keeps move with them, and the origin hooks move the points that helpers keep in the world, such as the place of a force field. A world that reaches far from its origin moves it back near the camera, since floats lose precision far from it, and the physics world of a `nodes::World` moves with the origin of its 3D tree, through `nodes3d::NodeTree3D::shiftOrigin`. Throws `std::invalid_argument` for an offset that is not finite, and `std::logic_error` inside a step and once the world is destroyed.
    void shiftOrigin(math::Vec3 offset);

    // The place of the origin in 64 bits, which every shift moves, and the move to another place, which does nothing for the place where the origin is.
    [[nodiscard]] math::DVec3 getOrigin() const noexcept {
        return origin;
    }
    void setOrigin(math::DVec3 value);

    // Whether the world runs a step now, whose hooks cannot move the origin.
    [[nodiscard]] bool isStepping() const noexcept {
        return stepping;
    }

    // Whether the backend moves the bodies now, inside a step between the hooks before it and those after it, when only a contact filter runs and the world takes no call.
    [[nodiscard]] bool isAdvancing() const noexcept {
        return advancing;
    }

    // Adds a function that the world calls with the offset of every shift of its origin, once the bodies moved, until its connection or its owner ends or the world is destroyed. Throws `std::invalid_argument` without a function and `std::logic_error` once the world is destroyed.
    core::Connection addOriginHook(OriginHook hook, core::Lifetime owner = {});

    // Copies the transform of every body into the values, seven floats for each body in order, `x`, `y`, `z` and the `x`, `y`, `z` and `w` of its rotation, or moves every body to them, which syncs thousands of models with their bodies in one call. With a blend from 0 to 1, a world that interpolates gives each body between its transforms of the last two steps. Every body must be a live body of the world, and the values must hold seven floats for each one. Throws `std::invalid_argument` otherwise, and `std::logic_error` for a blend in a world that does not interpolate.
    void readTransforms(std::span<const Body3D> bodies, std::span<float> values, std::optional<float> blend = std::nullopt) const;
    void writeTransforms(std::span<const Body3D> bodies, std::span<const float> values);

    // Returns the transform of a body between the last two steps, which draws it smoothly when frames and fixed steps do not line up. Bodies that the world did not see move, including those a teleport placed, keep their current transform. Throws `std::logic_error` unless the world interpolates.
    [[nodiscard]] Body3D::Transform getInterpolatedTransform(const Body3D& body, float blend) const;

    // Fills the list with the bodies that are awake, the dynamic and kinematic bodies that moved in the last step or will move in the next, which costs only as much as the bodies that are awake, so a world at rest lists none. It clears the list first and allocates nothing once the list grew. Throws `std::logic_error` once the world is destroyed.
    void collectAwakeBodies(std::vector<Body3D>& bodies);

    // The number of a live body among all that the world ever held, which no other body of the world takes, while the id of a body that went comes back once its slot was reused often enough. The Lua layer keeps one value for each body by it.
    [[nodiscard]] std::uint64_t getBodySerial(const Body3D& body) const;

    // Moves the ids of the bodies removed since the last call into `ids`, which lets owners of per-body data release it without scanning every body.
    void takeDestroyedBodies(std::vector<std::uint64_t>& ids);

    // The closest hit of a ray, any hit, which stops at the first one it finds and suits a line of sight, or every surface that the ray enters from its start. A ray without end reaches as far as the bodies of the world, and a ray of length zero hits nothing. Queries never change the world, and the ones that fill a list clear it first and allocate nothing once it grew. Every query throws `std::invalid_argument` with a sentence that names what to change for a value out of its range, such as a point farther than a thousand kilometers from the origin or a shape without a volume, and for bodies to ignore that are not live bodies of this world, and `std::logic_error` once the world is destroyed.
    [[nodiscard]] std::optional<RaycastHit3D> raycast(const math::Ray3D& ray, const PhysicsQueryFilter3D& filter = {});
    [[nodiscard]] std::optional<RaycastHit3D> raycastAny(const math::Ray3D& ray, const PhysicsQueryFilter3D& filter = {});
    void raycastAll(const math::Ray3D& ray, std::vector<RaycastHit3D>& hits, const PhysicsQueryFilter3D& filter = {});

    // The hits of a solid shape that moves by `motion` from where it starts, the closest one, any one or every one, where a shape that overlaps a body where it starts hits it at the fraction 0. A shape that does not move hits nothing, and `overlapShape` finds what it overlaps.
    [[nodiscard]] std::optional<RaycastHit3D> castShape(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, const PhysicsQueryFilter3D& filter = {});
    [[nodiscard]] std::optional<RaycastHit3D> castShapeAny(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, const PhysicsQueryFilter3D& filter = {});
    void castShapeAll(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, std::vector<RaycastHit3D>& hits, const PhysicsQueryFilter3D& filter = {});

    // Every part of a body that a solid shape overlaps where it stands, with how deep it reaches and the way out, or each body it overlaps once, which suits a trigger area that the app checks itself.
    void collideShape(const CollisionShape3D& shape, const Body3D::Transform& transform, std::vector<ShapeHit3D>& hits, const PhysicsQueryFilter3D& filter = {});
    void overlapShape(const CollisionShape3D& shape, const Body3D::Transform& transform, std::vector<Body3D>& bodies, const PhysicsQueryFilter3D& filter = {});

    // The bodies whose shape holds the point or overlaps the sphere, each once, such as what lies under a finger or in the blast of an explosion, and the bodies whose bounds overlap the box, which the broad phase alone answers, so it costs the least and finds bodies near the box that a shape query would leave out.
    void queryPoint(math::Vec3 point, std::vector<Body3D>& bodies, const PhysicsQueryFilter3D& filter = {});
    void querySphere(const math::Sphere3D& sphere, std::vector<Body3D>& bodies, const PhysicsQueryFilter3D& filter = {});
    void queryBox(const math::Box3D& box, std::vector<Body3D>& bodies, const PhysicsQueryFilter3D& filter = {});

    // Casts every ray of the batch and keeps the closest hit of each. The rays spread over the workers of the job system, with the thread of the call taking its share. Throws as `raycast` does for a ray of the batch, and `std::logic_error` while a world casts the batch in the background.
    void raycastBatch(RayBatch3D& batch, const PhysicsQueryFilter3D& filter = {});

    // Casts the batch on the workers of the job system while frames go on and calls `completion` on the frame thread once every ray is cast, unless the owner ended by then. Until then the batch takes no change, and a call that changes the world first finishes the casts on its own thread, so a cast never sees the world change. Throws as `raycastBatch` does, and `std::logic_error` without the job system of the engine.
    void raycastBatchAsync(const std::shared_ptr<RayBatch3D>& batch, const PhysicsQueryFilter3D& filter, std::function<void()> completion, core::Lifetime owner = {});

    // The settings that change while the world lives. Each setter throws `std::invalid_argument` for a value out of its range, as `WorldSettings3D::validate` checks it.
    void setGravity(math::Vec3 value);
    [[nodiscard]] math::Vec3 getGravity() const noexcept {
        return settings.gravity;
    }
    void setCollisionSteps(int value);
    [[nodiscard]] int getCollisionSteps() const noexcept {
        return settings.collisionSteps;
    }
    void setVelocitySteps(int value);
    [[nodiscard]] int getVelocitySteps() const noexcept {
        return settings.velocitySteps;
    }
    void setPositionSteps(int value);
    [[nodiscard]] int getPositionSteps() const noexcept {
        return settings.positionSteps;
    }
    void setSleepEnabled(bool value);
    [[nodiscard]] bool isSleepEnabled() const noexcept {
        return settings.sleepEnabled;
    }
    void setTimeBeforeSleep(float value);
    [[nodiscard]] float getTimeBeforeSleep() const noexcept {
        return settings.timeBeforeSleep;
    }
    void setSleepVelocity(float value);
    [[nodiscard]] float getSleepVelocity() const noexcept {
        return settings.sleepVelocity;
    }
    void setSpeculativeContactDistance(float value);
    [[nodiscard]] float getSpeculativeContactDistance() const noexcept {
        return settings.speculativeContactDistance;
    }
    void setPenetrationSlop(float value);
    [[nodiscard]] float getPenetrationSlop() const noexcept {
        return settings.penetrationSlop;
    }
    void setRestitutionThreshold(float value);
    [[nodiscard]] float getRestitutionThreshold() const noexcept {
        return settings.restitutionThreshold;
    }
    void setHitThreshold(float value);
    [[nodiscard]] float getHitThreshold() const noexcept {
        return settings.hitThreshold;
    }

    // The removal of internal edges that new bodies take unless they set their own.
    void setEnhancedInternalEdgeRemoval(bool value) noexcept {
        settings.enhancedInternalEdgeRemoval = value;
    }
    [[nodiscard]] bool hasEnhancedInternalEdgeRemoval() const noexcept {
        return settings.enhancedInternalEdgeRemoval;
    }
    [[nodiscard]] bool isInterpolating() const noexcept {
        return settings.interpolate;
    }

    // The settings of the world as they are now, with the limits it was made with.
    [[nodiscard]] const WorldSettings3D& getSettings() const noexcept {
        return settings;
    }
    // The backend that simulates the world, which makes the shapes of its bodies and which the world keeps alive.
    [[nodiscard]] const Backend3D& getBackend() const noexcept {
        return *backend;
    }
    [[nodiscard]] std::string_view getBackendName() const noexcept {
        return backend->getName();
    }

    // What the backend of the world offers besides the bodies.
    [[nodiscard]] const PhysicsCapabilities3D& getCapabilities() const noexcept {
        return capabilities;
    }

    // Throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED` when the backend does not name a capability that a helper of the world needs, with what the backend lacks as the end of the sentence, such as `simulates no joints`, so the helper fails as it is made and never inside a step.
    void requireCapability(bool named, std::string_view lacks) const;
    [[nodiscard]] float getLastStep() const noexcept {
        return lastStep;
    }

    // The key of the slot and generation of the world, which its handles keep, or 0 once the world is destroyed.
    [[nodiscard]] std::uint64_t getKey() const noexcept {
        return key;
    }

    // Throws `std::logic_error` once the world is destroyed.
    [[nodiscard]] WorldStats3D getStats() const;

    // Draws the shapes of the bodies and soft bodies and the joints with their limits, in meters through a debug drawing of a view of 3D, as the drawing `physics3d` does for every world. A destroyed world draws nothing.
    void debugDraw(const debug::DebugDrawClient& target) const;

    // Hashes the whole state that the steps advance bit for bit, so two runs that should match compare one number. Throws `std::logic_error` once the world is destroyed.
    [[nodiscard]] std::uint64_t computeStateHash() const;

    // Writes the state of the world into `state`, reusing its memory: every body, soft body and joint with its settings and the contacts that its steps advance, the shape of every body and character, the settings, the contact rules and the origin of the world and the state of every helper, so `restore` brings the world back to it and the steps after it run as they ran after the save, bit for bit, with the same state hash. What the senses remember and what the hooks and the contact listeners of the app keep stays out, and the app keeps it itself. Throws `std::logic_error` once the world is destroyed.
    void save(WorldState3D& state) const;

    // Takes the world back to a state that `save` wrote, in this world or in another one that holds the same bodies, soft bodies, joints and helpers, made in the same order. The bodies draw where the state puts them, without motion between. Throws `std::invalid_argument` with a sentence for a state that no world saved and for a state of a world that holds other ones, which leave the world as it was, and `std::logic_error` once the world is destroyed.
    void restore(const WorldState3D& state);

    // Writes the portable state of the world into `bytes`, which it clears first, in a format of Haylen with a version that no update of the physics library changes: the gravity, every body that the app added with its type, the kind of its shape, its place, its velocities, its sleep and its properties, and every joint between those bodies with its state. A save of a game keeps the bytes in a file, and a server sends them to a player who joins a match or to every player to correct their worlds. The bodies of characters, vehicles and articulations, soft bodies and the joints that hold them stay out, and the app keeps their state itself. Throws `std::logic_error` once the world is destroyed.
    void encode(std::vector<std::byte>& bytes) const;

    // Takes the world to a portable state that `encode` wrote, in this world or in another one that holds the same bodies and joints, made in the same order, such as a world that loads the same level and adds the same objects. The reader checks every byte and every value, and the bodies and joints of the world, before it changes anything, so a refused state leaves the world as it was. The steps after it run steadily from the bodies where the state puts them, without the contacts that a saved state of `save` holds, so they match the steps of the world that wrote it closely but not bit for bit. Throws `PortableStateError3D` for a state that is damaged, was not made by this version of Haylen or holds other bodies or joints, and `std::logic_error` once the world is destroyed.
    void decode(std::span<const std::byte> bytes);

  private:
    [[nodiscard]] static std::shared_ptr<Backend3D> requireBackend(std::shared_ptr<Backend3D> source);

    friend class Articulation3D;
    friend class ArticulationContacts3D;
    friend class Body3D;
    friend class PortableState3D;
    friend class Character3D;
    friend class Characters3DService;
    friend class ForceField3D;
    friend class GltfPhysics3D;
    friend class Ragdoll3D;
    friend class Ragdolls3DService;
    friend class RigidCharacter3D;
    friend class Senses3D;
    friend class TrackedVehicle3D;
    friend class Vehicles3DService;
    friend class WheeledVehicle3D;
    friend class Joint3D;
    friend class Joints3DService;
    friend class SoftBody3D;

    // The limits that break a joint, which the world checks after every step.
    struct BreakLimits {
        std::optional<float> force;
        std::optional<float> torque;
    };

    struct Breakable {
        Simulation3D::JointId id = 0;
        BreakLimits limits;
    };

    // A vertex of a soft body that follows a point of a body, in the space of the body.
    struct SoftAttachment {
        Simulation3D::SoftBodyId softBody = 0;
        std::uint32_t vertex = 0;
        Simulation3D::BodyId body = 0;
        math::Vec3 local{};
    };

    // The transforms a body had after the last two steps it moved in, or where it was placed since then, at the slot of the body, with the last step that moved it.
    struct Motion {
        std::uint64_t step = 0;
        Body3D::Transform previous;
        Body3D::Transform current;
    };

    static debug::ObjectCounter& bodyCounter;

    // Throws `std::logic_error` once the world is destroyed.
    [[nodiscard]] Simulation3D& getSimulation() const;
    void checkLive() const;

    // Returns the simulation for a call that changes it, once every batch that reads it in the background finished. Throws `std::logic_error` once the world is destroyed.
    [[nodiscard]] Simulation3D& changeSimulation();
    void finishReads();

    // Hands the simulation the bridge while the world holds listeners or rules.
    void updateContactHandler();

    // The filter of the simulation, with the ids of the bodies to ignore in `ignoredIds`, which the call reuses.
    [[nodiscard]] Simulation3D::QueryFilter resolveFilter(const PhysicsQueryFilter3D& filter);

    // How far a ray needs to reach within the bounds of the bodies, or nothing when it can hit nothing.
    [[nodiscard]] static std::optional<float> reachOf(const math::Ray3D& ray, const math::Box3D& bounds);

    [[nodiscard]] RaycastHit3D makeHit(const Simulation3D::Hit& hit, float castLength, float reach);

    // Fills the hits with the points where the shape touches the parts of the bodies near it, as `Simulation3D::collideContacts` finds them, for a solver of contacts of its own.
    void collideContacts(const CollisionShape3D& shape, const Body3D::Transform& transform, std::vector<ShapeHit3D>& hits, const PhysicsQueryFilter3D& filter);
    [[nodiscard]] std::optional<RaycastHit3D> castRay(const math::Ray3D& ray, Simulation3D::Collect collect, const PhysicsQueryFilter3D& filter);
    [[nodiscard]] std::optional<RaycastHit3D> castShape(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, Simulation3D::Collect collect, const PhysicsQueryFilter3D& filter);
    void checkShapeQuery(const CollisionShape3D& shape, const Body3D::Transform& transform) const;
    void takeBodies(std::vector<Body3D>& bodies);

    // Checks every ray of a batch, marks the batch as cast and returns the bounds of the bodies that its rays reach within.
    [[nodiscard]] math::Box3D prepareBatch(const RayBatch3D& batch) const;
    void castBatchRays(RayBatch3D& batch, std::size_t begin, std::size_t end, const Simulation3D::QueryFilter& filter, const math::Box3D& bounds);

    // Checks the settings with a changed value and hands them to the simulation, so a value out of range leaves the world as it was.
    void reconfigure(const WorldSettings3D& changed);
    void reportLimits(const Simulation3D::StepReport& report);

    // Sorts the events of the last step of the simulation into the lists of the world.
    void collectEvents();
    [[nodiscard]] ContactEvent3D makeContact(const Simulation3D::Event& event);
    void recordMotion();
    void recordMove(Simulation3D::BodyId id);

    // Runs the step of the backend, which takes no call until it ends.
    Simulation3D::StepReport advance(float deltaSeconds);
    [[nodiscard]] Body3D::Transform blendMotion(Simulation3D::BodyId id, float blend) const;
    void checkTransforms(std::span<const Body3D> bodies, std::size_t valueCount) const;

    // Fills `transformIds` with the ids of the bodies, the storage that every read and write of transforms and every saved state reuses.
    void collectIds(std::span<const Body3D> bodies) const;

    // Counts the body that the simulation made, or throws `std::length_error` when the simulation made none because the world holds `maxBodies` bodies.
    [[nodiscard]] Body3D adoptBody(std::optional<Simulation3D::BodyId> id);

    // The body leaves the simulation and the count of bodies, and the world lists it as destroyed. Called by `Body3D` and by characters once the body is gone.
    void forgetBody(Simulation3D::BodyId id);

    // Starts the motion between steps of a body where it was added or where a teleport placed it, so it draws there at once and its next step draws from there.
    void restartMotion(Simulation3D::BodyId id);

    // Gives a body that joined the world the next serial.
    void numberBody(Simulation3D::BodyId id);

    // Starts the motion of every body where a restored state placed it.
    void restartMotions();

    // Finds the ground of every rigid character again, which a portable state put on other ground than the last step left it on.
    void findGrounds();

    // Hashes the bodies, soft bodies and joints of the simulation and the helpers, which a state must match to restore.
    [[nodiscard]] std::uint64_t computeLayoutHash() const;

    // Takes back what a state holds beside the simulation, or returns false for a state that ends first.
    [[nodiscard]] bool restoreSettings(WorldState3D::Reader& reader);
    [[nodiscard]] bool restoreShapes(WorldState3D::Reader& reader);
    [[nodiscard]] bool restoreHelpers(WorldState3D::Reader& reader);

    // Fills `transformIds` with the bodies whose shape a state holds.
    void collectShapedBodies() const;

    // The soft body leaves the simulation with its attachments.
    void destroySoftBody(Simulation3D::SoftBodyId id);
    void attachSoftVertex(Simulation3D::SoftBodyId softBody, std::uint32_t vertex, const Body3D& body);
    void detachSoftVertex(Simulation3D::SoftBodyId softBody, std::uint32_t vertex);

    // Moves each attached vertex to where its body carries its point by the end of the step, and lets go of the vertices whose body or soft body is gone, which stay pinned where they are.
    void moveAttachedVertices(float deltaSeconds);

    void removeJoint(Simulation3D::JointId id);
    [[nodiscard]] BreakLimits getBreakLimits(Simulation3D::JointId id) const;
    void setBreakLimits(Simulation3D::JointId id, const BreakLimits& limits);
    void breakJoints();
    void checkJointBodies(Joint3D::Type type, const Body3D& first, const std::optional<Body3D>& second, const Joint3D::Options& options) const;

    // Hands the contacts of the simulation to the listeners of the world, with handles of the world.
    class ListenerBridge final : public Simulation3D::ContactHandler {
      public:
        explicit ListenerBridge(PhysicsWorld3D& owner) noexcept : world(owner) {}

        [[nodiscard]] bool validate(Simulation3D::BodyId first, Simulation3D::BodyId second) override;
        void adjust(const Simulation3D::Event& contact, ContactListener3D::Settings& material) override;

      private:
        [[nodiscard]] static std::shared_ptr<Backend3D> requireBackend(std::shared_ptr<Backend3D> source);

        PhysicsWorld3D& world;
    };

    // The rays of a batch that one thread casts in a row.
    static constexpr std::size_t kBatchChunk = 64;

    WorldSettings3D settings;
    std::shared_ptr<Backend3D> backend;
    PhysicsCapabilities3D capabilities;
    core::JobSystem* jobs = nullptr;
    std::unique_ptr<Simulation3D> simulation;
    std::uint64_t key = 0;
    Simulation3D::StepReport reported;
    float lastStep = 0.0F;
    std::size_t bodyCount = 0;

    core::Signal<float> beforeHooks;
    core::Signal<float> afterHooks;
    core::Signal<math::Vec3> originHooks;
    core::Signal<> destroyHooks;

    // Whether a hook of the end waits for its call, and whether the world ends now or ended.
    bool destroyHooksWait = false;
    bool ending = false;

    // The helpers in the order they were added, which saves, restores and hashes keep.
    std::vector<WorldHelper3D*> helpers;

    // The helpers of the world that plugins reach, in the order they were made.
    std::vector<Character3D*> characters;
    std::vector<RigidCharacter3D*> rigidCharacters;
    std::vector<WheeledVehicle3D*> wheeledVehicles;
    std::vector<TrackedVehicle3D*> trackedVehicles;
    std::vector<Ragdoll3D*> ragdolls;

    // The articulations of the world in the order they were made, which each step solves.
    std::vector<Articulation3D*> articulations;

    // Steps the articulations, once the world has one.
    std::unique_ptr<ArticulationIslands3D> articulationIslands;

    std::vector<Motion> motions;
    std::vector<Simulation3D::BodyId> activeBodies;

    // The bodies that moved in the step before the last one, among which are those that fell asleep in the last one.
    std::vector<Simulation3D::BodyId> movedBodies;
    std::uint64_t motionStep = 0;
    std::vector<std::uint64_t> destroyedBodies;

    // The serial of the body in each slot, and the one of the newest body.
    std::vector<std::uint64_t> bodySerials;
    std::uint64_t lastSerial = 0;
    std::vector<Breakable> breakables;
    std::vector<SoftAttachment> softAttachments;
    std::vector<Simulation3D::SoftBodyId> softBodyIds;
    std::vector<float> softVertices;
    std::vector<JointBreak> jointBreaks;
    mutable std::vector<Simulation3D::BodyId> transformIds;

    // The storage that queries reuse, so a query allocates nothing once it grew.
    std::vector<Simulation3D::Hit> queryHits;
    std::vector<Simulation3D::BodyId> queryBodies;
    std::vector<Simulation3D::BodyId> ignoredIds;

    // The batches of rays that the workers cast in the background, which every change finishes first and whose hits move with the origin until the app hears of them, or nothing without a job system.
    std::unique_ptr<physics::BatchReads<RayBatch3D>> reads;
    math::DVec3 origin;
    bool stepping = false;
    bool advancing = false;

    std::vector<ContactEvent3D> contactBegins;
    std::vector<ContactEvent3D> contactPersists;
    std::vector<ContactEvent3D> contactEnds;
    std::vector<ContactEvent3D> contactHits;
    std::vector<SensorEvent3D> sensorBegins;
    std::vector<SensorEvent3D> sensorEnds;
    std::vector<Body3D> wokenBodies;
    std::vector<Body3D> sleepingBodies;
    std::vector<ContactListener3D*> listeners;
    ContactRules3D contactRules;
    ListenerBridge bridge{*this};
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::PhysicsWorld3D::StepPhase> : EnumTable<haylen::physics3d::PhysicsWorld3D::StepPhase> {
    static constexpr std::array<Entry, 2> kNames{{{"before", Value::Before}, {"after", Value::After}}};
};

} // namespace haylen::core
