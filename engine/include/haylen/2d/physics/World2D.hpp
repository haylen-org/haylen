#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Backend2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/QueryFilter2D.hpp"
#include "haylen/2d/physics/RayBatch2D.hpp"
#include "haylen/2d/physics/RaycastHit2D.hpp"
#include "haylen/2d/physics/SensorEvent2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/2d/physics/WorldSettings2D.hpp"
#include "haylen/2d/physics/WorldStats2D.hpp"
#include "haylen/core/EnumTable.hpp"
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

class QueryJobs2D;
class WorldQueries2D;

// A 2D physics world in world units, which the simulation of its backend steps. The world checks every value before it reaches the simulation. Events collected during `step` stay available until the next step.
class World2D final {
  public:
    // The most sub-steps of one step, far more than any simulation needs.
    static constexpr int kMaxSubSteps = 64;
    // A world steps on at most this many threads.
    static constexpr int kMaxThreads = 32;

    // A joint the last step destroyed because its force or torque passed its break limit in one of its sub-steps, with the force and torque it held at the end of the step.
    struct JointBreak {
        Joint2D joint;
        Body2D first;
        Body2D second;
        math::Vec2 force{};
        float torque = 0.0F;
    };

    // Hooks run before the simulation advances, where forces apply, or after it, where the new positions are known.
    enum class StepPhase : std::uint8_t {
        Before,
        After,
    };

    using StepHook = std::function<void(float deltaSeconds)>;

    // Throws `std::invalid_argument` when the scale is not positive, there is no sub-step or thread, or more than one thread has no job system, `std::runtime_error` when the process holds as many live worlds as it keeps, and passes on the `std::runtime_error` of a backend that cannot make another simulation.
    World2D(const WorldSettings2D& initial, Backend2D& source, core::JobSystem* jobSystem = nullptr);
    ~World2D();

    World2D(const World2D&) = delete;
    World2D& operator=(const World2D&) = delete;

    // Ends the simulation at once with its bodies, shapes, joints and step hooks, before the last owner lets the object go. Every handle of the world turns invalid, and every later call that needs the simulation throws `std::logic_error`. Destroying a destroyed world does nothing.
    void destroy();
    [[nodiscard]] bool isDestroyed() const noexcept {
        return simulation == nullptr;
    }

    // Throws `std::invalid_argument` for a material, damping, continuous threshold or sleep threshold out of its range and for a chain that is a sensor, and as the simulation does for a shape it cannot build at its scale.
    Body2D addBody(const Body2D::Options& options = {});

    // Anchors are world positions. Distance joints keep the anchors apart, at their current distance unless a length is given. Revolute joints pin the bodies at `anchorA`, prismatic and wheel joints slide along the axis, and weld joints glue the bodies. Mouse joints pull `anchorB` on the second body toward a target that starts there and moves with the first body, with 4 hertz, a damping ratio of 1 and enough force to accelerate the second body at a thousand meters per second squared unless the options set them. Motor joints drive the second body on a spring of 10 hertz and a damping ratio of 1, unless the options set them, toward its current offset and angle from the first.
    // Prismatic motors, distance motors, mouse joints and motor joints limit their force with `maxMotorForce`, and revolute motors, wheel motors and motor joints limit their torque with `maxMotorTorque`. A joint with a break force or torque is destroyed by the first step that loads it to them in one of its sub-steps.
    // Revolute and prismatic joints measure their angle from the pose the bodies have at creation, so revolute limits are angles away from that pose. Throws `std::invalid_argument` for a distance joint shorter than 0.005 meters, revolute limits beyond 0.99 pi radians, any limits whose lower value is above the upper one and negative break limits.
    Joint2D addJoint(Joint2D::Type type, Body2D first, Body2D second, const Joint2D::Options& options = {});

    // Releases the length limits of the ropes that lost a link, runs the hooks before the step, advances the simulation, which breaks the joints loaded beyond their limits, and runs the hooks after the step.
    void step(float deltaSeconds);

    // Adds a function that runs at the given phase of every step until it is removed or the world is destroyed, which is how vehicles, force fields and fluids act on the world, and returns its id. A hook may add and remove hooks, and may destroy the world, which ends the step: each phase runs the hooks it had when it began, except those removed since.
    std::uint64_t addStepHook(StepPhase phase, StepHook hook);
    void removeStepHook(std::uint64_t id);

    // Adds a listener that takes part in every contact of the world on the threads of its steps, as `ContactListener2D` describes, until it is removed or the world is destroyed. The listener must outlive its place in the world. Adding a listener twice or removing one that the world does not hold does nothing. Throws `std::logic_error` once the world is destroyed.
    void addContactListener(ContactListener2D& listener);
    void removeContactListener(ContactListener2D& listener);

    // Copies the position and rotation of every body into the values, three floats for each body in order, or moves every body to them, which syncs thousands of sprites with their bodies in one call. With a blend from 0 to 1, a world that interpolates gives each body between its transforms of the last two steps. Every body must belong to the world, and the values must hold three floats for each one.
    void readTransforms(std::span<const Body2D> bodies, std::span<float> values, std::optional<float> blend = std::nullopt) const;
    void writeTransforms(std::span<const Body2D> bodies, std::span<const float> values);

    // Returns the transform of a body between the last two steps, which draws it smoothly when frames and fixed steps do not line up. Bodies the world did not see move, including those a teleport placed, keep their current transform. Throws `std::logic_error` unless the world interpolates.
    [[nodiscard]] Body2D::Transform getInterpolatedTransform(const Body2D& body, float blend) const;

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
    void setMaxSpeed(float value);
    [[nodiscard]] float getMaxSpeed() const noexcept {
        return *settings.maxSpeed;
    }
    void setContactHertz(float value);
    [[nodiscard]] float getContactHertz() const noexcept {
        return settings.contactHertz;
    }
    void setContactDampingRatio(float value);
    [[nodiscard]] float getContactDampingRatio() const noexcept {
        return settings.contactDampingRatio;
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

    [[nodiscard]] const std::vector<ContactEvent2D>& getContactBegins() const;
    [[nodiscard]] const std::vector<ContactEvent2D>& getContactEnds() const;
    [[nodiscard]] const std::vector<ContactEvent2D>& getContactHits() const;
    [[nodiscard]] const std::vector<SensorEvent2D>& getSensorBegins() const;
    [[nodiscard]] const std::vector<SensorEvent2D>& getSensorEnds() const;
    [[nodiscard]] const std::vector<JointBreak>& getJointBreaks() const noexcept {
        return jointBreaks;
    }

    // Moves the ids of the bodies destroyed since the last call into `ids`, which lets owners of per-body data release it without scanning every body.
    void takeDestroyedBodies(std::vector<std::uint64_t>& ids);

    // The closest hit of a ray, any hit, which stops at the first one it finds and suits a line of sight, or every hit in order from the start of the ray, such as the walls that a bullet passes through. A ray that starts inside a shape does not hit it, a ray without end reaches as far as a world holds bodies, and a ray of length zero hits nothing. Queries never change the world, and the ones that fill a list clear it first and allocate nothing once it grew. Every query throws `std::invalid_argument` with a sentence that names what to change for a value out of its range, such as a point that is not finite or lies past the hundred kilometers around the origin that a world holds, and for bodies to ignore that are not live bodies of this world, and `std::logic_error` once the world is destroyed.
    [[nodiscard]] std::optional<RaycastHit2D> raycast(const math::Ray2D& ray, const QueryFilter2D& filter = {});
    [[nodiscard]] std::optional<RaycastHit2D> raycastAny(const math::Ray2D& ray, const QueryFilter2D& filter = {});
    void raycastAll(const math::Ray2D& ray, std::vector<RaycastHit2D>& hits, const QueryFilter2D& filter = {});

    // The hits of a shape that moves by `motion` from where it starts, the closest one, any one or every one, where a shape that overlaps a body where it starts hits it at the fraction 0 with a zero normal. A shape that does not move hits nothing, and `overlapShape` finds what it overlaps.
    [[nodiscard]] std::optional<RaycastHit2D> castShape(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const QueryFilter2D& filter = {});
    [[nodiscard]] std::optional<RaycastHit2D> castShapeAny(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const QueryFilter2D& filter = {});
    void castShapeAll(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, std::vector<RaycastHit2D>& hits, const QueryFilter2D& filter = {});

    // The bodies that a shape overlaps where it stands, each once, such as the bodies in the swing of a sword.
    void overlapShape(const CollisionShape2D& shape, const Body2D::Transform& transform, std::vector<Body2D>& bodies, const QueryFilter2D& filter = {});

    // The bodies with a part that holds the point or overlaps the circle, each once, such as what lies under a finger or in the blast of an explosion, and the bodies with a part whose bounds overlap the rectangle, which the broad phase alone answers, so it costs the least and finds bodies near the rectangle that a shape query would leave out.
    void queryPoint(math::Vec2 point, std::vector<Body2D>& bodies, const QueryFilter2D& filter = {});
    void queryCircle(const math::Circle2D& circle, std::vector<Body2D>& bodies, const QueryFilter2D& filter = {});
    void queryRect(const math::Rect2D& rect, std::vector<Body2D>& bodies, const QueryFilter2D& filter = {});

    // The bodies with a part within `radius` of the point, each once and nearest first, where bodies that hold the point come first, which finds thin bodies under a finger.
    void pick(math::Vec2 point, float radius, std::vector<Body2D>& bodies, const QueryFilter2D& filter = {});

    // Casts every ray of the batch and keeps the closest hit of each. The rays spread over the workers of the job system of the world, with the thread of the call taking its share. Throws as `raycast` does for a ray of the batch, `std::invalid_argument` for a filter with an `accept` function, which the workers cannot run, and `std::logic_error` while a world casts the batch in the background.
    void raycastBatch(RayBatch2D& batch, const QueryFilter2D& filter = {});

    // Casts the batch on the workers of the job system while frames go on and calls `completion` on the frame thread once every ray is cast. Until then the batch takes no change, and a call that changes the world first finishes the casts on its own thread, so a cast never sees the world change. Throws as `raycastBatch` does, and `std::logic_error` without the job system of the engine.
    void raycastBatchAsync(const std::shared_ptr<RayBatch2D>& batch, const QueryFilter2D& filter, std::function<void()> completion);

    // Hashes the transforms and velocities of the bodies bit for bit, so two runs that should match can compare one number.
    [[nodiscard]] std::uint64_t computeStateHash(std::span<const Body2D> bodies) const;

    // Draws shape outlines, joints and contacts into a debug drawing, such as the open canvas of the 2D renderer, which helps while tuning collisions.
    void debugDraw(const debug::DebugDrawClient& target) const;

    [[nodiscard]] float getPixelsPerMeter() const noexcept {
        return settings.pixelsPerMeter;
    }
    [[nodiscard]] std::size_t getBodyCount() const;
    [[nodiscard]] std::size_t getAwakeBodyCount() const;
    [[nodiscard]] WorldStats2D getStats() const;
    [[nodiscard]] core::JobSystem* getJobs() const noexcept {
        return jobs;
    }

    // The backend that simulates the world, which outlives it.
    [[nodiscard]] const Backend2D& getBackend() const noexcept {
        return backend;
    }
    [[nodiscard]] std::string_view getBackendName() const noexcept {
        return backend.getName();
    }

    // The simulation of the world, which helpers of the engine and of plugins read. Throws `std::logic_error` once the world is destroyed.
    [[nodiscard]] const Simulation2D& getSimulation() const;

  private:
    friend class Body2D;
    friend class Character2D;
    friend class Fluid2D;
    friend class ForceField2D;
    friend class Joint2D;
    friend class Rope2D;
    friend class WorldQueries2D;

    // Hands the contacts of the simulation to the listeners of the world with handles of its bodies.
    class ListenerBridge final : public Simulation2D::ContactHandler {
      public:
        explicit ListenerBridge(World2D& owner) noexcept : world(owner) {}

        [[nodiscard]] bool validate(Simulation2D::BodyId first, Simulation2D::BodyId second) override;
        void adjust(const Simulation2D::Contact& contact, ContactListener2D::Settings& material) override;

      private:
        World2D& world;
    };

    struct Hook {
        std::uint64_t id = 0;
        StepPhase phase = StepPhase::Before;
        StepHook function;
        bool removed = false;
    };

    // Drops the hooks a phase took into the shared list of running hooks when the phase ends, even when a hook throws.
    class RunningScope final {
      public:
        RunningScope(std::vector<std::shared_ptr<Hook>>& list, std::size_t size) noexcept : entries(list), base(size) {}
        ~RunningScope() {
            entries.resize(base);
        }

        RunningScope(const RunningScope&) = delete;
        RunningScope& operator=(const RunningScope&) = delete;

      private:
        std::vector<std::shared_ptr<Hook>>& entries;
        std::size_t base;
    };

    // A joint that holds only while every joint of its chain holds, such as the length limit of a rope, which goes once any link of the rope is cut or broken.
    struct ChainTie {
        std::uint64_t joint = 0;
        std::vector<std::uint64_t> chain;
    };

    // The transforms a body had after the last two steps it moved in, indexed by the slot of the body.
    struct Motion {
        std::uint64_t id = 0;
        std::uint64_t step = 0;
        Body2D::Transform previous;
        Body2D::Transform current;
    };

    // The events of the last step, converted from the simulation only when something reads them.
    struct Events {
        std::vector<ContactEvent2D> contactBegins;
        std::vector<ContactEvent2D> contactEnds;
        std::vector<ContactEvent2D> contactHits;
        std::vector<SensorEvent2D> sensorBegins;
        std::vector<SensorEvent2D> sensorEnds;
        std::vector<Simulation2D::Contact> read;
        bool contactsRead = false;
        bool sensorsRead = false;
    };

    static debug::ObjectCounter& bodyCounter;
    static debug::ObjectCounter& contactCounter;

    // Revolute limits stay within this many radians of zero, short of the half turn where the angle of the joint wraps.
    static const float kRevoluteLimit;

    // The shortest distance joint, in meters.
    static constexpr float kMinJointLength = 0.005F;

    // Throws `std::logic_error` once the world is destroyed.
    void checkLive() const;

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

    void tieToChain(const Joint2D& joint, std::span<const Joint2D> chain);
    void releaseBrokenChains();
    void runHooks(StepPhase phase, float deltaSeconds);
    void collectJointBreaks();
    void recordMotion();
    void readContacts(Simulation2D::Event kind, std::vector<ContactEvent2D>& target) const;
    void readContactEvents() const;
    void readSensors(Simulation2D::Event kind, std::vector<SensorEvent2D>& target) const;
    void readSensorEvents() const;
    void checkTransforms(std::span<const Body2D> bodies, std::size_t valueCount) const;
    void forgetBody(std::uint64_t id);
    [[nodiscard]] Body2D::Transform blendMotion(const Body2D& body, float blend) const;
    [[nodiscard]] Joint2D::Options checkJoint(Joint2D::Type type, Body2D first, Body2D second, const Joint2D::Options& options) const;

    WorldSettings2D settings;
    Backend2D& backend;
    core::JobSystem* jobs = nullptr;
    std::unique_ptr<Simulation2D> simulation;
    std::uint64_t key = 0;
    float lastStep = 0.0F;
    float hookMilliseconds = 0.0F;
    std::unique_ptr<WorldQueries2D> queries;
    mutable Events events;
    std::vector<JointBreak> jointBreaks;
    std::vector<std::uint64_t> destroyedBodies;
    std::vector<std::shared_ptr<Hook>> hooks;

    // The hooks of the phases that run, which every phase reuses, so a step allocates nothing once it has grown. A phase that a hook starts by stepping the world again takes its hooks above those of the phase it interrupts.
    std::vector<std::shared_ptr<Hook>> runningHooks;
    std::uint64_t nextHook = 1;
    std::vector<ChainTie> chainTies;
    std::vector<Motion> motions;
    std::vector<Simulation2D::Move> moves;
    std::uint64_t motionStep = 0;

    // The simulation calls the bridge of the listeners on the threads of its step, so the listeners only change between steps.
    std::vector<ContactListener2D*> listeners;
    ListenerBridge bridge{*this};

    // The batches of rays that the workers cast in the background.
    std::vector<std::shared_ptr<QueryJobs2D>> pendingReads;

    debug::TrackedCount liveBodies{bodyCounter};
    debug::TrackedCount liveContacts{contactCounter};
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::World2D::StepPhase> : EnumTable<haylen::physics2d::World2D::StepPhase> {
    static constexpr std::array<Entry, 2> kNames{{{"before", Value::Before}, {"after", Value::After}}};
};

} // namespace haylen::core
