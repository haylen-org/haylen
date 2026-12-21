#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/QueryFilter2D.hpp"
#include "haylen/2d/physics/RayBatch2D.hpp"
#include "haylen/2d/physics/RaycastHit2D.hpp"
#include "haylen/2d/physics/SensorEvent2D.hpp"
#include "haylen/2d/physics/WorldSettings2D.hpp"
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

class StepTasks2D;
class WorldQueries2D;

// Box2D world in world units. Events collected during `step` stay available until the next step.
class World2D final {
  public:
    // The most sub-steps of one step, far more than any simulation needs.
    static constexpr int kMaxSubSteps = 64;
    // Box2D steps a world on at most this many threads.
    static constexpr int kMaxThreads = 32;
    // A world of more than one thread steps on its threads only while this many bodies are awake, because below it waking the workers costs more than they save.
    static constexpr int kParallelBodies = 1000;

    // One-way platforms keep contacts whose normal leans at least this much toward their direction. A body starts standing on one only when it is at most `kOneWayDepth` meters inside it, or reached that depth within the step, so a body that rises halfway through falls back instead of popping up. A body that stands on one keeps standing however deep a fast landing left it, while the solver pushes it out.
    static constexpr float kOneWayThreshold = 0.5F;
    static constexpr float kOneWayDepth = 0.02F;

    // The counts of the world and the time each phase of the last step took.
    struct Stats {
        int bodies = 0;
        int awakeBodies = 0;
        int shapes = 0;
        int contacts = 0;
        int joints = 0;
        int islands = 0;
        float stepMilliseconds = 0.0F;
        float collideMilliseconds = 0.0F;
        float solveMilliseconds = 0.0F;
        float continuousMilliseconds = 0.0F;
        float sleepMilliseconds = 0.0F;
        float hookMilliseconds = 0.0F;
    };

    // A joint the last step destroyed because its force or torque passed its break limit in one of its sub-steps, with the force and torque it held at the end of the step.
    struct JointBreak {
        Joint2D joint;
        Body2D first;
        Body2D second;
        math::Vec2 force{};
        float torque = 0.0F;
    };

    struct Transform {
        math::Vec2 position{};
        float rotation = 0.0F;
    };

    // Hooks run before Box2D advances, where forces apply, or after it, where the new positions are known.
    enum class StepPhase : std::uint8_t {
        Before,
        After,
    };

    using StepHook = std::function<void(float deltaSeconds)>;

    // Throws `std::invalid_argument` when the scale is not positive, there is no sub-step or thread, or more than one thread has no job system, and `std::runtime_error` when Box2D holds too many worlds already.
    explicit World2D(const WorldSettings2D& settings = kDefaultSettings, core::JobSystem* jobSystem = nullptr);
    ~World2D();

    World2D(const World2D&) = delete;
    World2D& operator=(const World2D&) = delete;

    // Destroys the Box2D world at once with its bodies, shapes, joints and step hooks, before the last owner lets the object go. Every handle of the world turns invalid, and every later call that needs the Box2D world throws `std::logic_error`. Destroying a destroyed world does nothing.
    void destroy();
    [[nodiscard]] bool isDestroyed() const noexcept {
        return handle == 0;
    }

    Body2D addBody(const Body2D::Options& options = {});

    // Anchors are world positions. Distance joints keep the anchors apart, at their current distance unless a length is given. Revolute joints pin the bodies at `anchorA`, prismatic and wheel joints slide along the axis, and weld joints glue the bodies. Mouse joints pull `anchorB` on the second body toward a target that starts there and moves with the first body, with 4 hertz, a damping ratio of 1 and enough force to accelerate the second body at a thousand meters per second squared unless the options set them. Motor joints drive the second body on a spring of 10 hertz and a damping ratio of 1, unless the options set them, toward its current offset and angle from the first.
    // Prismatic motors, distance motors, mouse joints and motor joints limit their force with `maxMotorForce`, and revolute motors, wheel motors and motor joints limit their torque with `maxMotorTorque`. A joint with a break force or torque is destroyed by the first step that loads it to them in one of its sub-steps.
    // Revolute and prismatic joints measure their angle from the pose the bodies have at creation, so revolute limits are angles away from that pose. Throws `std::invalid_argument` for a distance joint shorter than 0.005 meters, revolute limits beyond 0.99 pi radians, any limits whose lower value is above the upper one and negative break limits.
    Joint2D addJoint(Joint2D::Type type, Body2D first, Body2D second, const Joint2D::Options& options = {});

    // Releases the length limits of the ropes that lost a link, runs the hooks before the step, advances the world, breaks the joints loaded beyond their limits and runs the hooks after the step.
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
    [[nodiscard]] Transform getInterpolatedTransform(const Body2D& body, float blend) const;

    // Changing gravity wakes every body, so sleeping piles react.
    void setGravity(math::Vec2 value);
    [[nodiscard]] math::Vec2 getGravity() const;
    void wakeAll();

    // Throws `std::invalid_argument` for fewer than one sub-step.
    void setSubSteps(int value);
    [[nodiscard]] int getSubSteps() const noexcept {
        return subSteps;
    }
    void setContinuousEnabled(bool value);
    [[nodiscard]] bool isContinuousEnabled() const;
    void setSleepEnabled(bool value);
    [[nodiscard]] bool isSleepEnabled() const;
    void setMaxSpeed(float value);
    [[nodiscard]] float getMaxSpeed() const;
    void setContactHertz(float value);
    [[nodiscard]] float getContactHertz() const noexcept {
        return contactHertz;
    }
    void setContactDampingRatio(float value);
    [[nodiscard]] float getContactDampingRatio() const noexcept {
        return contactDampingRatio;
    }
    void setContactPushSpeed(float value);
    [[nodiscard]] float getContactPushSpeed() const noexcept {
        return contactPushSpeed;
    }
    void setRestitutionThreshold(float value);
    [[nodiscard]] float getRestitutionThreshold() const;
    void setHitThreshold(float value);
    [[nodiscard]] float getHitThreshold() const;
    [[nodiscard]] int getThreads() const noexcept {
        return threads;
    }
    [[nodiscard]] bool isInterpolating() const noexcept {
        return interpolate;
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
    [[nodiscard]] std::optional<RaycastHit2D> castShape(const CollisionShape2D& shape, const Transform& start, math::Vec2 motion, const QueryFilter2D& filter = {});
    [[nodiscard]] std::optional<RaycastHit2D> castShapeAny(const CollisionShape2D& shape, const Transform& start, math::Vec2 motion, const QueryFilter2D& filter = {});
    void castShapeAll(const CollisionShape2D& shape, const Transform& start, math::Vec2 motion, std::vector<RaycastHit2D>& hits, const QueryFilter2D& filter = {});

    // The bodies that a shape overlaps where it stands, each once, such as the bodies in the swing of a sword.
    void overlapShape(const CollisionShape2D& shape, const Transform& transform, std::vector<Body2D>& bodies, const QueryFilter2D& filter = {});

    // The bodies with a part that holds the point or overlaps the circle, each once, such as what lies under a finger or in the blast of an explosion, and the bodies with a part whose bounds overlap the rectangle, which the broad phase alone answers, so it costs the least and finds bodies near the rectangle that a shape query would leave out.
    void queryPoint(math::Vec2 point, std::vector<Body2D>& bodies, const QueryFilter2D& filter = {});
    void queryCircle(const math::Circle2D& circle, std::vector<Body2D>& bodies, const QueryFilter2D& filter = {});
    void queryRect(const math::Rect2D& rect, std::vector<Body2D>& bodies, const QueryFilter2D& filter = {});

    // The bodies with a part within `radius` of the point, each once and nearest first, where bodies that hold the point come first, which finds thin bodies under a finger.
    void pick(math::Vec2 point, float radius, std::vector<Body2D>& bodies, const QueryFilter2D& filter = {});

    // Casts every ray of the batch and keeps the closest hit of each. The rays spread over the workers of the job system of the world, with the thread of the call taking its share. Throws as `raycast` does for a ray of the batch, and `std::invalid_argument` for a filter with an `accept` function, which the workers cannot run.
    void raycastBatch(RayBatch2D& batch, const QueryFilter2D& filter = {});

    // Hashes the transforms and velocities of the bodies bit for bit, so two runs that should match can compare one number.
    [[nodiscard]] std::uint64_t computeStateHash(std::span<const Body2D> bodies) const;

    // Draws shape outlines, joints and contacts into a debug drawing, such as the open canvas of the 2D renderer, which helps while tuning collisions.
    void debugDraw(const debug::DebugDrawClient& target) const;

    [[nodiscard]] float getPixelsPerMeter() const noexcept {
        return pixelsPerMeter;
    }
    [[nodiscard]] std::size_t getBodyCount() const;
    [[nodiscard]] std::size_t getAwakeBodyCount() const;
    [[nodiscard]] Stats getStats() const;
    [[nodiscard]] core::JobSystem* getJobs() const noexcept {
        return jobs;
    }
    // Returns the Box2D world. Throws `std::logic_error` once the world is destroyed.
    [[nodiscard]] std::uint32_t getHandle() const;

  private:
    friend class Body2D;
    friend class BodyParts2D;
    friend class Character2D;
    friend class Joint2D;
    friend class Rope2D;
    friend class WorldQueries2D;
    class ContactFilter;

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

    // The shape of a body with the settings that its parts share, which Box2D does not hold.
    struct BodyShape {
        std::shared_ptr<const CollisionShape2D> shape;
        Material2D material;
        CollisionFilter2D filter;
        bool sensor = false;
        Body2D::Events events;
    };

    struct OneWayPlatform {
        math::Vec2 direction{};
        math::Vec2 worldDirection{};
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
        Transform previous;
        Transform current;
    };

    // The events of the last step, converted from Box2D only when something reads them.
    struct Events {
        std::vector<ContactEvent2D> contactBegins;
        std::vector<ContactEvent2D> contactEnds;
        std::vector<ContactEvent2D> contactHits;
        std::vector<SensorEvent2D> sensorBegins;
        std::vector<SensorEvent2D> sensorEnds;
        bool contactsRead = false;
        bool sensorsRead = false;
    };

    static const WorldSettings2D kDefaultSettings;
    static debug::ObjectCounter& bodyCounter;
    static debug::ObjectCounter& contactCounter;

    // The spring of a motor joint of 10 hertz and a damping ratio of 1 closes most of its gap within a frame, as stiff as a joint that corrects a third of its error in every sub-step.
    static constexpr float kMouseHertz = 4.0F;
    static constexpr float kMouseDampingRatio = 1.0F;
    static constexpr float kMouseAcceleration = 1000.0F;
    static constexpr float kMouseTurnFriction = 0.01F;
    static constexpr float kMotorHertz = 10.0F;
    static constexpr float kMotorDampingRatio = 1.0F;

    // Box2D keeps revolute limits within this many radians of zero.
    static const float kRevoluteLimit;

    // Throws `std::logic_error` once the world is destroyed.
    void checkLive() const;

    // Reports the bodies and contacts of the world to the debug statistics.
    void countObjects();

    void tieToChain(const Joint2D& joint, std::span<const Joint2D> chain);
    void releaseBrokenChains();
    void runHooks(StepPhase phase, float deltaSeconds);
    void prepareOneWayPlatforms(float deltaSeconds);
    void breakJoints();
    void recordMotion();
    void readContactEvents() const;
    void readSensorEvents() const;
    void checkTransforms(std::span<const Body2D> bodies, std::size_t valueCount) const;
    void applyContactTuning();

    // Whether the parts of a body ask Box2D for the pre-solve callback, which one-way platforms and contact listeners need, and turns it on or off for every part of the world.
    [[nodiscard]] bool needsPreSolve(bool oneWay) const noexcept {
        return oneWay || !listeners.empty();
    }
    void updatePreSolve();
    void forgetBody(std::uint64_t id);
    [[nodiscard]] Transform blendMotion(const Body2D& body, float blend) const;
    static void checkLimits(Joint2D::Type type, const Joint2D::Options& options);
    [[nodiscard]] static float getMouseTurnFriction(std::uint64_t body, float force);

    std::uint32_t handle = 0;
    float pixelsPerMeter = 64.0F;
    int subSteps = 4;
    int threads = 1;
    bool interpolate = false;
    float contactHertz = 30.0F;
    float contactDampingRatio = 10.0F;
    float contactPushSpeed = 0.0F;
    float lastStep = 0.0F;
    float hookMilliseconds = 0.0F;
    core::JobSystem* jobs = nullptr;
    std::unique_ptr<StepTasks2D> tasks;
    std::unique_ptr<WorldQueries2D> queries;
    mutable Events events;
    std::vector<JointBreak> jointBreaks;
    std::vector<std::uint64_t> destroyedBodies;
    std::vector<std::shared_ptr<Hook>> hooks;

    // The hooks of the phases that run, which every phase reuses, so a step allocates nothing once it has grown. A phase that a hook starts by stepping the world again takes its hooks above those of the phase it interrupts.
    std::vector<std::shared_ptr<Hook>> runningHooks;
    std::uint64_t nextHook = 1;
    // Box2D builds mouse joints as motor joints, so the world remembers which motor joints are mouse joints.
    std::unordered_set<std::uint64_t> mouseJoints;
    std::vector<ChainTie> chainTies;
    std::vector<Motion> motions;
    std::uint64_t motionStep = 0;

    // The pre-solve callback of Box2D reads these and the listeners while the world steps, maybe on several threads, so they only change between steps.
    std::unordered_map<std::uint64_t, OneWayPlatform> oneWayShapes;
    std::unordered_map<std::uint64_t, float> droppingBodies;
    std::unordered_map<std::uint64_t, BodyShape> bodyShapes;
    // The bodies created with fast rotation, which Box2D does not report, so a body that moves to another world keeps it.
    std::unordered_set<std::uint64_t> fastBodies;
    std::vector<ContactListener2D*> listeners;
    std::unique_ptr<ContactFilter> contactFilter;

    debug::TrackedCount liveBodies{bodyCounter};
    debug::TrackedCount liveContacts{contactCounter};
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::World2D::StepPhase> : EnumTable<haylen::physics2d::World2D::StepPhase> {
    static constexpr std::array<Entry, 2> kNames{{{"before", Value::Before}, {"after", Value::After}}};
};

} // namespace haylen::core
