#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/physics/Backend2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/2d/physics/ContactRules2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/PhysicsCapabilities2D.hpp"
#include "haylen/2d/physics/PhysicsQueryFilter2D.hpp"
#include "haylen/2d/physics/Ragdoll2D.hpp"
#include "haylen/2d/physics/RayBatch2D.hpp"
#include "haylen/2d/physics/RaycastHit2D.hpp"
#include "haylen/2d/physics/SensorEvent2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/2d/physics/WorldHelper2D.hpp"
#include "haylen/2d/physics/WorldSettings2D.hpp"
#include "haylen/2d/physics/WorldStats2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedCount.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::debug {
class DebugDrawClient;
}

namespace haylen::physics2d {

class Character2D;
class RigidCharacter2D;
class TopDownVehicle2D;
class Vehicle2D;
class WorldQueries2D;

// A 2D physics world in world units, which the simulation of its backend steps. The world checks every value before it reaches the simulation. Events collected during `step` stay available until the next step.
class PhysicsWorld2D final {
  public:
    // The most sub-steps of one step, far more than any simulation needs.
    static constexpr int kMaxSubSteps = 64;
    // A world steps on at most this many threads.
    static constexpr int kMaxThreads = 32;

    // A joint the last step destroyed because its force or torque passed its break limit in one of its sub-steps, with its bodies, where a joint to the world has no second one, and the load it held at the end of the step.
    struct JointBreak {
        Joint2D joint;
        Body2D first;
        std::optional<Body2D> second;
        Joint2D::Load load{};
    };

    // Hooks run before the simulation advances, where forces apply, or after it, where the new positions are known.
    enum class StepPhase : std::uint8_t {
        Before,
        After,
    };

    using StepHook = std::function<void(float deltaSeconds)>;

    // The state of a world at one moment, as `save` writes it, so a `core::StatePart` of the world keeps it by step for the snapshots of a simulation, such as a game that rolls back. It is exact to the bit and private to the worlds of the process, so it never goes to a file or over the network: the players of a match send their inputs and compare the state hashes of their worlds instead.
    class State final {
      public:
        // Whether a world saved into the state.
        [[nodiscard]] bool isSaved() const noexcept {
            return !bytes.empty();
        }

      private:
        [[nodiscard]] static std::shared_ptr<Backend2D> requireBackend(std::shared_ptr<Backend2D> source);

        friend class PhysicsWorld2D;

        // The bytes of the simulation, and what the world and its helpers keep beside it.
        std::vector<std::byte> bytes;
        std::vector<std::byte> values;
        std::vector<std::byte> helperBytes;
        std::vector<Simulation2D::BodyShape> shapes;
        std::uint64_t layout = 0;
    };

    // The world keeps its backend alive. Throws `std::invalid_argument` without a backend, when a setting is not finite or out of the range that its setter keeps, the scale is not positive, there is no sub-step or thread, or more than one thread has no job system, `std::runtime_error` when the process holds as many live worlds as it keeps, and passes on the `std::runtime_error` of a backend that cannot make another simulation.
    PhysicsWorld2D(const WorldSettings2D& initial, std::shared_ptr<Backend2D> source, core::JobSystem* jobSystem = nullptr);
    ~PhysicsWorld2D();

    PhysicsWorld2D(const PhysicsWorld2D&) = delete;
    PhysicsWorld2D& operator=(const PhysicsWorld2D&) = delete;

    // Ends the simulation at once with its bodies, shapes, joints and step hooks, before the last owner lets the object go. Every handle of the world turns invalid, and every later call that needs the simulation throws `std::logic_error`. Destroying a destroyed world does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isDestroyed() const noexcept {
        return simulation == nullptr;
    }

    // Throws `std::invalid_argument` for a material, damping, continuous threshold or sleep threshold out of its range and for a chain that is a sensor, and as the simulation does for a shape it cannot build at its scale.
    Body2D addBody(const Body2D::Options& options = {});

    // Joins two bodies of this world, or holds the first body to the world without a second one, as `Joint2D::Options` describes. Throws `std::invalid_argument` for a body that is not a live body of this world, a filter joint without a second body, and options out of their range, such as a distance joint shorter than 0.005 meters, limits of a hinge beyond 0.99 pi radians, a lower limit above the upper one, a motor that the type cannot drive and negative break limits.
    Joint2D addJoint(Joint2D::Type type, const Body2D& first, const std::optional<Body2D>& second, const Joint2D::Options& options = {});

    // Releases the length limits of the ropes that lost a link, runs the hooks before the step, advances the simulation, which breaks the joints loaded beyond their limits, and runs the hooks after the step.
    void step(float deltaSeconds);

    // Whether the backend moves the bodies now, inside a step between the hooks before it and those after it, when only a contact filter runs and the world takes no call.
    [[nodiscard]] bool isAdvancing() const noexcept {
        return advancing;
    }

    // Adds a function that runs at the given phase of every step until its connection or its owner ends or the world is destroyed, which is how vehicles, force fields and fluids act on the world. A hook may add and remove hooks, and may destroy the world, which ends the step: each phase runs the hooks it had when it began, except those that ended since. Throws `std::invalid_argument` without a function and `std::logic_error` once the world is destroyed.
    core::Connection addStepHook(StepPhase phase, StepHook hook, core::Lifetime owner = {});

    // Adds a function that runs once when the world ends, before its simulation goes, which is how what acts on the world, such as its senses, ends with it. A function may disconnect other functions, which then never run, and a function added while the world ends runs after them. A function must not let an exception escape, since the end of a world cannot fail. Throws `std::invalid_argument` without a function and `std::logic_error` once the world is destroyed.
    core::Connection addDestroyHook(std::function<void()> hook, core::Lifetime owner = {});

    // Adds a listener that takes part in every contact of the world on the threads of its steps, as `ContactListener2D` describes, until it is removed or the world is destroyed. The listener must outlive its place in the world. Adding a listener twice or removing one that the world does not hold does nothing. Throws `std::logic_error` once the world is destroyed.
    void addContactListener(ContactListener2D& listener);
    void removeContactListener(ContactListener2D& listener);

    // Replaces the contact rules of the world, which act on every contact from the next step on, as `ContactRules2D` describes. Throws as `ContactRules2D::validate` does, and `std::logic_error` once the world is destroyed.
    void setContactRules(ContactRules2D value);
    [[nodiscard]] const ContactRules2D& getContactRules() const noexcept {
        return contactRules;
    }

    // Adds a helper whose own state joins the saved states, the layout and the state hash of the world, as `WorldHelper2D` describes, until it is removed. The helper must outlive its place in the world. Adding a helper twice or removing one that the world does not hold does nothing.
    void addHelper(WorldHelper2D& helper);
    void removeHelper(WorldHelper2D& helper) noexcept;

    // Copies the position and rotation of every body into the values, three floats for each body in order, or moves every body to them, which syncs thousands of sprites with their bodies in one call. With a blend from 0 to 1, a world that interpolates gives each body between its transforms of the last two steps. Every body must belong to the world, and the values must hold three floats for each one.
    void readTransforms(std::span<const Body2D> bodies, std::span<float> values, std::optional<float> blend = std::nullopt) const;
    void writeTransforms(std::span<const Body2D> bodies, std::span<const float> values);

    // Returns the transform of a body between the last two steps, which draws it smoothly when frames and fixed steps do not line up. Bodies the world did not see move, including those a teleport placed, keep their current transform. Throws `std::logic_error` unless the world interpolates.
    [[nodiscard]] Body2D::Transform getInterpolatedTransform(const Body2D& body, float blend) const;

    // Fills the list with the bodies that are awake, the dynamic and kinematic bodies that the last step moved with those that fell asleep in it, which costs only as much as the bodies that are awake, so a world at rest lists none. It clears the list first and allocates nothing once the list grew. Throws `std::logic_error` once the world is destroyed.
    void collectAwakeBodies(std::vector<Body2D>& bodies);

    // Changing gravity wakes every body, so sleeping piles react.
    void setGravity(math::Vec2 value);
    [[nodiscard]] math::Vec2 getGravity() const noexcept {
        return settings.gravity;
    }
    void wakeAll();

    // Throws `std::invalid_argument` for fewer than one sub-step.
    void setSubSteps(int value);
    [[nodiscard]] int getSubSteps() const noexcept {
        return settings.subSteps;
    }
    void setContinuousEnabled(bool value);
    [[nodiscard]] bool isContinuousEnabled() const noexcept {
        return settings.continuous;
    }

    // Turning sleep off wakes every body.
    void setSleepEnabled(bool value);
    [[nodiscard]] bool isSleepEnabled() const noexcept {
        return settings.sleepEnabled;
    }
    void setMaxLinearSpeed(float value);
    [[nodiscard]] float getMaxLinearSpeed() const noexcept {
        return *settings.maxLinearSpeed;
    }
    // The frequency and the damping of the contacts are above 0.
    void setContactSpring(const Joint2D::Spring& value);
    [[nodiscard]] const Joint2D::Spring& getContactSpring() const noexcept {
        return settings.contactSpring;
    }
    void setContactPushSpeed(float value);
    [[nodiscard]] float getContactPushSpeed() const noexcept {
        return *settings.contactPushSpeed;
    }
    void setRestitutionThreshold(float value);
    [[nodiscard]] float getRestitutionThreshold() const noexcept {
        return *settings.restitutionThreshold;
    }
    void setHitThreshold(float value);
    [[nodiscard]] float getHitThreshold() const noexcept {
        return *settings.hitThreshold;
    }
    [[nodiscard]] int getThreads() const noexcept {
        return settings.threads;
    }
    [[nodiscard]] bool isInterpolating() const noexcept {
        return settings.interpolate;
    }
    // Tells whether a body passes through one-way platforms now because of `Body2D::dropThrough`.
    [[nodiscard]] bool isDroppingThrough(const Body2D& body) const;

    [[nodiscard]] float getLastStep() const noexcept {
        return lastStep;
    }

    // The events of the last step, which the switches of `Body2D::Events` ask for, in an order that the same steps repeat. Those of the bodies that woke or fell asleep also hold the changes since the step before, such as a body that the app woke. They stay until the next step, and a body of an event may be gone.
    [[nodiscard]] const std::vector<ContactEvent2D>& getContactBegins() const;
    [[nodiscard]] const std::vector<ContactEvent2D>& getContactPersists() const;
    [[nodiscard]] const std::vector<ContactEvent2D>& getContactEnds() const;
    [[nodiscard]] const std::vector<ContactEvent2D>& getContactHits() const;
    [[nodiscard]] const std::vector<SensorEvent2D>& getSensorBegins() const;
    [[nodiscard]] const std::vector<SensorEvent2D>& getSensorEnds() const;
    [[nodiscard]] const std::vector<Body2D>& getWokenBodies() const;
    [[nodiscard]] const std::vector<Body2D>& getSleepingBodies() const;
    [[nodiscard]] const std::vector<JointBreak>& getJointBreaks() const noexcept {
        return jointBreaks;
    }

    // The number of a live body among all that the world ever held, which no other body of the world takes, while the id of a body that went comes back once its slot was reused often enough. The Lua layer keeps one value for each body by it.
    [[nodiscard]] std::uint64_t getBodySerial(const Body2D& body) const;

    // Moves the ids of the bodies removed since the last call into `ids`, which lets owners of per-body data release it without scanning every body.
    void takeDestroyedBodies(std::vector<std::uint64_t>& ids);

    // The closest hit of a ray, any hit, which stops at the first one it finds and suits a line of sight, or every hit in order from the start of the ray, such as the walls that a bullet passes through. A ray that starts inside a shape does not hit it, a ray without end reaches as far as a world holds bodies, and a ray of length zero hits nothing. Queries never change the world, and the ones that fill a list clear it first and allocate nothing once it grew. Every query throws `std::invalid_argument` with a sentence that names what to change for a value out of its range, such as a point that is not finite or lies past the hundred kilometers around the origin that a world holds, and for bodies to ignore that are not live bodies of this world, and `std::logic_error` once the world is destroyed.
    [[nodiscard]] std::optional<RaycastHit2D> raycast(const math::Ray2D& ray, const PhysicsQueryFilter2D& filter = {});
    [[nodiscard]] std::optional<RaycastHit2D> raycastAny(const math::Ray2D& ray, const PhysicsQueryFilter2D& filter = {});
    void raycastAll(const math::Ray2D& ray, std::vector<RaycastHit2D>& hits, const PhysicsQueryFilter2D& filter = {});

    // The hits of a shape that moves by `motion` from where it starts, the closest one, any one or every one, where a shape that overlaps a body where it starts hits it at the fraction 0 with a zero normal. A shape that does not move hits nothing, and `overlapShape` finds what it overlaps.
    [[nodiscard]] std::optional<RaycastHit2D> castShape(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const PhysicsQueryFilter2D& filter = {});
    [[nodiscard]] std::optional<RaycastHit2D> castShapeAny(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const PhysicsQueryFilter2D& filter = {});
    void castShapeAll(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, std::vector<RaycastHit2D>& hits, const PhysicsQueryFilter2D& filter = {});

    // The bodies that a shape overlaps where it stands, each once, such as the bodies in the swing of a sword.
    void overlapShape(const CollisionShape2D& shape, const Body2D::Transform& transform, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter = {});

    // The bodies with a part that holds the point or overlaps the circle, each once, such as what lies under a finger or in the blast of an explosion, and the bodies with a part whose bounds overlap the rectangle, which the broad phase alone answers, so it costs the least and finds bodies near the rectangle that a shape query would leave out.
    void queryPoint(math::Vec2 point, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter = {});
    void queryCircle(const math::Circle2D& circle, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter = {});
    void queryRect(const math::Rect2D& rect, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter = {});

    // The bodies with a part within `radius` of the point, each once and nearest first, where bodies that hold the point come first, which finds thin bodies under a finger.
    void pick(math::Vec2 point, float radius, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter = {});

    // Casts every ray of the batch and keeps the closest hit of each. The rays spread over the workers of the job system of the world, with the thread of the call taking its share. Throws as `raycast` does for a ray of the batch, `std::invalid_argument` for a filter with an `accept` function, which the workers cannot run, and `std::logic_error` while a world casts the batch in the background.
    void raycastBatch(RayBatch2D& batch, const PhysicsQueryFilter2D& filter = {});

    // Casts the batch on the workers of the job system while frames go on and calls `completion` on the frame thread once every ray is cast, unless the owner ended by then. Until then the batch takes no change, and a call that changes the world first finishes the casts on its own thread, so a cast never sees the world change. Throws as `raycastBatch` does, and `std::logic_error` without the job system of the engine.
    void raycastBatchAsync(const std::shared_ptr<RayBatch2D>& batch, const PhysicsQueryFilter2D& filter, std::function<void()> completion, core::Lifetime owner = {});

    // Hashes the whole state of the world bit for bit, the transforms, velocities and sleep of every body, the time it still drops through one-way platforms, the loads of every joint and the state of every helper, in an order that the same steps always give, so two runs or two players that should match compare one number.
    [[nodiscard]] std::uint64_t computeStateHash() const;

    // Writes the state of the world into `state`, reusing its memory: every body with its transform, velocities and sleep, every contact and joint with the impulses that warm the solver, the settings, the time left of the bodies that drop through one-way platforms and the state of every helper, such as the controls of a vehicle, the settings of a force field, the particles of a fluid and the ground of a character, so `restore` brings the world back to it and the steps after it run as they ran after the save, bit for bit, with the same state hash. What a step hook that is no helper keeps of its own stays out, and its owner keeps it. Throws `std::logic_error` once the world is destroyed.
    void save(State& state) const;

    // Takes the world back to a state that `save` wrote, in this world or in another one that holds the same bodies, parts, joints and helpers, made in the same order at the same scale. The bodies draw where the state puts them, without motion between, and the events of the last step start empty. Throws `std::invalid_argument` with a sentence for a state that no world saved and for a state of a world that holds other bodies, parts, joints or helpers, such as a body added or a joint broken since the save, or whose bodies changed their materials, filters, sensor flags or events since then, which leave the world as it was, and `std::logic_error` once the world is destroyed.
    void restore(const State& state);

    // Draws shape outlines, joints and contacts into a debug drawing, such as the open canvas of the 2D renderer, which helps while tuning collisions.
    void debugDraw(const debug::DebugDrawClient& target) const;

    [[nodiscard]] float getPixelsPerMeter() const noexcept {
        return settings.pixelsPerMeter;
    }

    // The key of the slot and generation of the world, which the handles of its bodies and joints keep.
    [[nodiscard]] std::uint64_t getKey() const noexcept {
        return key;
    }
    [[nodiscard]] std::size_t getBodyCount() const;
    [[nodiscard]] std::size_t getActiveBodyCount() const;
    [[nodiscard]] WorldStats2D getStats() const;
    [[nodiscard]] core::JobSystem* getJobs() const noexcept {
        return jobs;
    }

    // The backend that simulates the world, which the world keeps alive.
    [[nodiscard]] const Backend2D& getBackend() const noexcept {
        return *backend;
    }
    [[nodiscard]] std::string_view getBackendName() const noexcept {
        return backend->getName();
    }

    // What the backend of the world offers besides the bodies.
    [[nodiscard]] const PhysicsCapabilities2D& getCapabilities() const noexcept {
        return capabilities;
    }

    // Throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED` when the backend does not name a capability that a helper of the world needs, with what the backend lacks as the end of the sentence, such as `simulates no joints`, so the helper fails as it is made and never inside a step.
    void requireCapability(bool named, std::string_view lacks) const;

    // The simulation of the world, which helpers of the engine and of plugins read. Throws `std::logic_error` once the world is destroyed.
    [[nodiscard]] const Simulation2D& getSimulation() const;

  private:
    [[nodiscard]] static std::shared_ptr<Backend2D> requireBackend(std::shared_ptr<Backend2D> source);

    friend class Body2D;
    friend class Character2D;
    friend class Characters2DService;
    friend class Fluid2D;
    friend class ForceField2D;
    friend class Joint2D;
    friend class Ragdoll2D;
    friend class Ragdolls2DService;
    friend class RigidCharacter2D;
    friend class Rope2D;
    friend class TopDownVehicle2D;
    friend class Vehicle2D;
    friend class Vehicles2DService;
    friend class WorldQueries2D;

    static constexpr const char* kContactSpringMessage = "The \"contactSpring\" of a physics world needs a \"frequency\" and a \"damping\" above 0.";

    // Throw `std::invalid_argument` for settings that no world starts with.
    static void checkValues(const WorldSettings2D& value);
    static math::Vec2 checkGravity(math::Vec2 value);

    // Hands the simulation the bridge while the world holds listeners or rules.
    void updateContactHandler();

    // Hands the contacts of the simulation to the rules and the listeners of the world with handles of its bodies.
    class ListenerBridge final : public Simulation2D::ContactHandler {
      public:
        explicit ListenerBridge(PhysicsWorld2D& owner) noexcept : world(owner) {}

        [[nodiscard]] bool validate(Simulation2D::BodyId first, Simulation2D::BodyId second) override;
        void adjust(const Simulation2D::Contact& contact, ContactListener2D::Settings& material) override;

      private:
        [[nodiscard]] static std::shared_ptr<Backend2D> requireBackend(std::shared_ptr<Backend2D> source);

        PhysicsWorld2D& world;
    };

    // A joint that holds only while every joint of its chain holds, such as the length limit of a rope, which goes once any link of the rope is cut or broken.
    struct ChainTie {
        std::uint64_t joint = 0;
        std::vector<std::uint64_t> chain;
    };

    // The transforms a body had after the last two steps it moved in, or where it was placed since then, indexed by the slot of the body, with the last step that moved it.
    struct Motion {
        std::uint64_t step = 0;
        Body2D::Transform previous;
        Body2D::Transform current;
    };

    // The events of the last step, converted from the simulation only when something reads them.
    struct Events {
        std::vector<ContactEvent2D> contactBegins;
        std::vector<ContactEvent2D> contactPersists;
        std::vector<ContactEvent2D> contactEnds;
        std::vector<ContactEvent2D> contactHits;
        std::vector<SensorEvent2D> sensorBegins;
        std::vector<SensorEvent2D> sensorEnds;
        std::vector<Body2D> wokenBodies;
        std::vector<Body2D> sleepingBodies;
        std::vector<Simulation2D::Contact> read;
        bool contactsRead = false;
        bool sensorsRead = false;
        bool bodiesRead = false;
    };

    static debug::ObjectCounter& bodyCounter;
    static debug::ObjectCounter& contactCounter;

    // Throws `std::logic_error` once the world is destroyed.
    void checkLive() const;

    // Hashes the bodies and joints of the simulation and the kinds of the helpers, which a state must match to restore.
    [[nodiscard]] std::uint64_t computeLayoutHash() const;

    // Returns the simulation for a call that changes it, once every batch that reads it in the background finished. Throws `std::logic_error` once the world is destroyed.
    [[nodiscard]] Simulation2D& changeSimulation();
    void finishReads();

    // Reports the bodies and contacts of the world to the debug statistics.
    void countObjects();

    // Keeps the settings and hands them to the simulation once the rays of every batch ended, since the rays read the settings on the workers.
    void configure(const WorldSettings2D& value);

    // Turns an id of the simulation into a handle, which is empty for 0.
    [[nodiscard]] Body2D toBody(Simulation2D::BodyId id) const noexcept;
    [[nodiscard]] ContactEvent2D toContactEvent(const Simulation2D::Contact& contact) const noexcept;
    [[nodiscard]] SensorEvent2D toSensorEvent(const Simulation2D::Contact& contact) const noexcept;

    // Lists a new ragdoll and forgets those that lost the body of their root part.
    void addRagdoll(const Ragdoll2D& ragdoll);

    void tieToChain(const Joint2D& joint, std::span<const Joint2D> chain);
    void releaseBrokenChains();
    void collectJointBreaks();
    void recordMotion();

    // Starts the motion between steps of a body where it was added or where a teleport or a restored state placed it, so its next step draws from there and never on the way from where it was.
    void restartMotion(std::uint64_t id);

    // Gives a body that joined the world the next serial.
    void numberBody(std::uint64_t id);
    void readContacts(Simulation2D::Event kind, std::vector<ContactEvent2D>& target) const;
    void readContactEvents() const;
    void readSensors(Simulation2D::Event kind, std::vector<SensorEvent2D>& target) const;
    void readSensorEvents() const;
    void readBodies(Simulation2D::Event kind, std::vector<Body2D>& target) const;
    void readBodyEvents() const;
    [[nodiscard]] bool restoreRules(std::span<const std::byte> values);
    void restoreShapes(const State& state);
    void checkTransforms(std::span<const Body2D> bodies, std::size_t valueCount) const;
    void forgetBody(std::uint64_t id);
    [[nodiscard]] Body2D::Transform blendMotion(const Body2D& body, float blend) const;

    WorldSettings2D settings;
    std::shared_ptr<Backend2D> backend;
    PhysicsCapabilities2D capabilities;
    core::JobSystem* jobs = nullptr;
    std::unique_ptr<Simulation2D> simulation;
    std::uint64_t key = 0;
    float lastStep = 0.0F;
    float hookTime = 0.0F;
    std::unique_ptr<WorldQueries2D> queries;
    mutable Events events;
    std::vector<JointBreak> jointBreaks;
    std::vector<std::uint64_t> destroyedBodies;

    // The serial of the body in each slot, and the one of the newest body.
    std::vector<std::uint64_t> bodySerials;
    std::uint64_t lastSerial = 0;
    core::Signal<float> beforeHooks;
    core::Signal<float> afterHooks;
    core::Signal<> destroyHooks;

    // Whether a hook of the end waits for its call, and whether the world ends now or ended.
    bool destroyHooksWait = false;
    bool ending = false;
    bool advancing = false;
    std::vector<ChainTie> chainTies;
    std::vector<Motion> motions;
    std::vector<Simulation2D::Move> moves;

    // The bodies whose shapes a save or a restore goes through, in the order of their ids.
    mutable std::vector<Simulation2D::BodyId> shapedBodies;
    std::uint64_t motionStep = 0;

    // The simulation calls the bridge of the listeners and the rules on the threads of its step, so both only change between steps.
    std::vector<ContactListener2D*> listeners;
    ContactRules2D contactRules;
    ListenerBridge bridge{*this};

    // The helpers in the order they were added, which saves, restores and hashes keep.
    std::vector<WorldHelper2D*> helpers;

    // The vehicles, the characters and the ragdolls that plugins reach, in the order they were made.
    std::vector<Vehicle2D*> vehicles;
    std::vector<TopDownVehicle2D*> topDownVehicles;
    std::vector<Character2D*> characters;
    std::vector<RigidCharacter2D*> rigidCharacters;
    std::vector<Ragdoll2D> ragdolls;

    // The batches of rays that the workers cast in the background, which every change finishes first, or nothing without a job system.
    std::unique_ptr<physics::BatchReads<RayBatch2D>> reads;

    debug::TrackedCount liveBodies{bodyCounter};
    debug::TrackedCount liveContacts{contactCounter};
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::PhysicsWorld2D::StepPhase> : EnumTable<haylen::physics2d::PhysicsWorld2D::StepPhase> {
    static constexpr std::array<Entry, 2> kNames{{{"before", Value::Before}, {"after", Value::After}}};
};

} // namespace haylen::core
