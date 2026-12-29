#pragma once

#include <box2d/box2d.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "2d/physics/box2d/ContactFilter2D.hpp"
#include "2d/physics/box2d/Joints2D.hpp"
#include "2d/physics/box2d/Queries2D.hpp"
#include "2d/physics/box2d/StepTasks2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics2d::box2d {

// A 2D world of Box2D, which keeps its bodies in meters and converts every value with the pixels per meter of its settings. The ids of bodies and joints are the stored ids of Box2D, and the parts of a body are its shapes. Box2D joins every joint to two bodies, so the simulation holds a static body without parts, its ground, which every joint to the world takes as its first Box2D body and which no caller sees.
class Simulation2D final : public physics2d::Simulation2D {
  public:
    // One-way platforms keep contacts whose normal leans at least this much toward their direction. A body starts standing on one only when it is at most `kOneWayDepth` meters inside it, or reached that depth within the step, so a body that rises halfway through falls back instead of popping up. A body that stands on one keeps standing however deep a fast landing left it, while the solver pushes it out.
    static constexpr float kOneWayThreshold = 0.5F;
    static constexpr float kOneWayDepth = 0.02F;

    // The open side of a one-way platform in the space of its body, and in the world as the last step began.
    struct OneWayPlatform {
        math::Vec2 direction{};
        math::Vec2 worldDirection{};
    };

    // A world of more than one thread steps on its threads while at least `parallelBodies` of its bodies are awake. Throws `std::runtime_error` when Box2D holds too many worlds already.
    Simulation2D(const WorldSettings2D& settings, core::JobSystem* jobs, int parallelBodies);
    ~Simulation2D() override;

    Simulation2D(const Simulation2D&) = delete;
    Simulation2D& operator=(const Simulation2D&) = delete;

    void step(float deltaSeconds) override;
    void readEvents(Event kind, std::vector<Contact>& contacts) const override;
    [[nodiscard]] std::span<const Break> getJointBreaks() const noexcept override {
        return breaks;
    }
    void readMoves(std::vector<Move>& moves) const override;
    void setContactHandler(ContactHandler* value) override;
    void configure(const WorldSettings2D& value) override;
    [[nodiscard]] WorldSettings2D getSettings() const override {
        return settings;
    }
    void wakeAll() override;
    [[nodiscard]] WorldStats2D getStats() const override;
    [[nodiscard]] std::size_t getActiveBodyCount() const override;
    void drawDebug(const debug::DebugDrawClient& target) const override;
    [[nodiscard]] std::uint64_t computeStateHash() const override;
    void collectBodies(std::vector<BodyId>& bodies) const override;
    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte> bytes) override;
    [[nodiscard]] std::uint64_t computeLayoutHash() const override;

    [[nodiscard]] BodyId addBody(const Body2D::Options& options) override;
    void destroyBody(BodyId id) override;
    [[nodiscard]] bool isBodyValid(BodyId id) const noexcept override;
    [[nodiscard]] std::size_t getBodySlot(BodyId id) const noexcept override;
    [[nodiscard]] Body2D::Type getBodyType(BodyId id) const override;
    void setBodyType(BodyId id, Body2D::Type value) override;
    [[nodiscard]] Body2D::Transform getBodyTransform(BodyId id) const override;
    void setBodyTransform(BodyId id, const Body2D::Transform& value) override;
    void moveBody(BodyId id, const Body2D::Transform& target, float seconds) override;
    [[nodiscard]] math::Vec2 getBodyVector(BodyId id, BodyVector which) const override;
    void setBodyLinearVelocity(BodyId id, math::Vec2 value) override;
    [[nodiscard]] float getBodyValue(BodyId id, BodyValue which) const override;
    void setBodyValue(BodyId id, BodyValue which, float value) override;
    [[nodiscard]] bool hasBodyFlag(BodyId id, BodyFlag which) const override;
    void setBodyFlag(BodyId id, BodyFlag which, bool value) override;
    [[nodiscard]] bool hasFastRotation(BodyId id) const override {
        return fastBodies.contains(id);
    }
    [[nodiscard]] Body2D::MotionLocks getMotionLocks(BodyId id) const override;
    void setMotionLocks(BodyId id, const Body2D::MotionLocks& value) override;
    [[nodiscard]] Body2D::MassData getMassData(BodyId id) const override;
    void setMassData(BodyId id, const Body2D::MassData& value) override;
    void resetMass(BodyId id) override;
    [[nodiscard]] math::Vec2 getVelocityAt(BodyId id, math::Vec2 point) const override;
    void pushBody(BodyId id, Push which, math::Vec2 value, std::optional<math::Vec2> point, bool wake) override;
    void turnBody(BodyId id, Push which, float value, bool wake) override;
    void setDroppingThrough(BodyId id, float seconds) override;
    [[nodiscard]] bool isDroppingThrough(BodyId id) const override {
        return std::ranges::find(droppingBodies, id, &DroppingBody::body) != droppingBodies.end();
    }
    [[nodiscard]] const BodyShape& getBodyShape(BodyId id) const override {
        return bodyShapes.at(id);
    }
    void setBodyShape(BodyId id, const BodyShape& value) override;
    void changeChildren(BodyId id, const std::shared_ptr<const CollisionShape2D>& compound, std::span<const std::uint32_t> removed, std::size_t added) override;
    void collectOverlaps(BodyId id, std::vector<BodyId>& bodies) const override;
    [[nodiscard]] math::Rect2D getBodyBounds(BodyId id) const override;
    void readBodyContacts(BodyId id, std::vector<Contact>& contacts) const override;
    [[nodiscard]] bool isTouching(BodyId id) const override;
    [[nodiscard]] std::vector<Body2D::Outline> getBodyOutlines(BodyId id) const override;
    void readParts(BodyId id, Space space, std::vector<Part>& parts) const override;
    void overlapParts(const math::Rect2D& rect, Space space, std::vector<Part>& parts) const override;
    void applyWind(PartId id, math::Vec2 wind, float drag, float lift, bool wake) override;
    [[nodiscard]] std::optional<math::Vec2> getClosestPoint(BodyId id, math::Vec2 point) const override;
    [[nodiscard]] bool isSolidPolygon(std::span<const math::Vec2> points) const override;
    [[nodiscard]] math::Vec2 toWorldPoint(BodyId id, math::Vec2 local) const override;
    [[nodiscard]] math::Vec2 toLocalPoint(BodyId id, math::Vec2 point) const override;
    [[nodiscard]] math::Vec2 toWorldVector(BodyId id, math::Vec2 local) const override;

    [[nodiscard]] JointId addJoint(Joint2D::Type type, BodyId first, std::optional<BodyId> second, const Joint2D::Options& options) override;
    void destroyJoint(JointId id) override;
    [[nodiscard]] bool isJointValid(JointId id) const noexcept override;
    [[nodiscard]] Joint2D::Type getJointType(JointId id) const override;
    [[nodiscard]] std::pair<BodyId, std::optional<BodyId>> getJointBodies(JointId id) const override;
    [[nodiscard]] bool isJointEnabled(JointId id) const override;
    void setJointEnabled(JointId id, bool value) override;
    void collectBodyJoints(BodyId id, std::vector<JointId>& joints) const override;
    [[nodiscard]] float getJointValue(JointId id, JointValue which) const override;
    void setJointValue(JointId id, JointValue which, float value) override;
    [[nodiscard]] math::Vec2 getJointVector(JointId id, JointVector which) const override;
    void setJointVector(JointId id, JointVector which, math::Vec2 value) override;
    [[nodiscard]] Joint2D::Load getJointLoad(JointId id) const override;
    [[nodiscard]] Joint2D::Spring getConstraintSpring(JointId id) const override;
    void setConstraintSpring(JointId id, const Joint2D::Spring& value) override;
    [[nodiscard]] Joint2D::Spring getJointSpring(JointId id) const override;
    void setJointSpring(JointId id, const Joint2D::Spring& value) override;
    [[nodiscard]] Joint2D::Motor getJointMotor(JointId id) const override;
    void setJointMotor(JointId id, const Joint2D::Motor& value) override;
    void setJointLimits(JointId id, float lower, float upper) override;

    // Gives the one part of the body of a character another capsule. The part stays the same one and the layout of the world with it, so a state saved before the change restores after it, and a part that has the capsule already, as after a restore, stays untouched.
    void setCharacterShape(BodyId id, std::shared_ptr<const CollisionShape2D> shape);

    [[nodiscard]] std::unique_ptr<physics2d::CharacterMotion2D> createCharacter(BodyId body, const Character2D::Options& options) override;

    [[nodiscard]] std::optional<Hit> castRay(const math::Ray2D& ray, Collect collect, const QueryFilter& filter) const override;
    void castRayAll(const math::Ray2D& ray, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    [[nodiscard]] std::optional<Hit> castShape(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, Collect collect, const QueryFilter& filter) const override;
    void castShapeAll(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    void overlapShape(const CollisionShape2D& shape, const Body2D::Transform& transform, const QueryFilter& filter, std::vector<BodyId>& bodies) const override;
    void queryPoint(math::Vec2 point, const QueryFilter& filter, std::vector<BodyId>& bodies) const override;
    void queryCircle(const math::Circle2D& circle, const QueryFilter& filter, std::vector<BodyId>& bodies) const override;
    void queryRect(const math::Rect2D& rect, const QueryFilter& filter, std::vector<BodyId>& bodies) const override;
    void pick(math::Vec2 point, float radius, const QueryFilter& filter, std::vector<BodyId>& bodies) const override;
    void findBodies(math::Vec2 center, float reach, std::uint32_t mask, BodyId self, std::vector<Nearby>& found) const override;
    [[nodiscard]] std::optional<BodyId> castLine(math::Vec2 from, math::Vec2 to, std::uint32_t mask, BodyId skipped, BodyId alsoSkipped) const override;
    [[nodiscard]] std::uint32_t getBodyCategory(BodyId id) const override;

    [[nodiscard]] b2WorldId getWorld() const noexcept {
        return world;
    }
    [[nodiscard]] b2BodyId getGround() const noexcept {
        return ground;
    }
    [[nodiscard]] float getScale() const noexcept {
        return settings.pixelsPerMeter;
    }
    [[nodiscard]] float getLastStep() const noexcept {
        return lastStep;
    }
    [[nodiscard]] ContactHandler* getContactHandler() const noexcept {
        return handler;
    }
    [[nodiscard]] const std::unordered_map<std::uint64_t, OneWayPlatform>& getOneWayShapes() const noexcept {
        return oneWayShapes;
    }
    [[nodiscard]] const ContactFilter2D& getContactFilter() const noexcept {
        return contactFilter;
    }

    // A stored id of Box2D without its world, which the hashes and the saved state keep, and the id of this world again.
    [[nodiscard]] static std::uint64_t toLocalId(std::uint64_t id) noexcept {
        return id & ~kWorldBits;
    }
    [[nodiscard]] std::uint64_t toWorldId(std::uint64_t local) const noexcept;

    // Whether a part asks Box2D for the pre-solve callback, which one-way platforms and the contact handler need.
    [[nodiscard]] bool needsPreSolve(bool oneWay) const noexcept {
        return oneWay || handler != nullptr;
    }

  private:
    friend class BodyParts2D;
    friend class Joints2D;

    // The bits of a stored id of Box2D that name its world, which the hashes and the saved state leave out, so two simulations built in the same order agree.
    static constexpr std::uint64_t kWorldBits = std::uint64_t{0xFFFF} << 16;

    // A body that drops through the one-way parts it touches for the seconds it has left.
    struct DroppingBody {
        std::uint64_t body = 0;
        float seconds = 0.0F;
    };

    // The velocities of a body that is not enabled, which Box2D forgets, so the body keeps them and takes them back once it is enabled again.
    struct HeldVelocity {
        std::uint64_t body = 0;
        b2Vec2 linear{};
        float angular = 0.0F;
    };

    // A body that reports when it wakes and falls asleep, with whether it was awake after the last step.
    struct SleepWatch {
        std::uint64_t body = 0;
        bool awake = false;
    };

    // A part of a body with the child of its compound that it belongs to.
    struct ChildPart {
        std::uint64_t part = 0;
        std::uint32_t child = 0;
    };

    struct PlatformPart {
        std::uint64_t part = 0;
        OneWayPlatform platform;
    };

    // Writes the image of Box2D into the bytes from `start` on and returns its size.
    [[nodiscard]] std::int32_t writeImage(std::vector<std::byte>& bytes, std::size_t start) const;

    // Fills `hashedBodies` with the bodies in the order of their ids, and `hashedJoints` with the joints whose second Box2D body is the body, so each joint goes once with one body.
    void sortBodies() const;
    void readOwnJoints(b2BodyId body) const;

    // Fills `hashedParts` with the parts of the body.
    void readBodyParts(b2BodyId body) const;

    // Box2D leaves what the parts keep out of its image of the world, so a state lists the parts of compounds with their children, the parts of one-way platforms and the target joints beside it.
    void writeParts(std::vector<std::byte>& bytes) const;
    [[nodiscard]] bool readParts(std::span<const std::byte>& bytes);
    [[nodiscard]] bool readTargetJoints(std::span<const std::byte>& bytes);
    [[nodiscard]] bool readFrictions(std::span<const std::byte>& bytes);

    // Take the time left of the bodies that drop through one-way platforms, the velocities of the bodies that are not enabled and the bodies that report their sleep from the front of the bytes, or return false for bytes that do not hold them.
    [[nodiscard]] bool readDroppingBodies(std::span<const std::byte>& bytes);
    [[nodiscard]] bool readHeldVelocities(std::span<const std::byte>& bytes);
    [[nodiscard]] bool readSleepWatches(std::span<const std::byte>& bytes);

    // The velocities of a body, whether it is enabled or not.
    [[nodiscard]] HeldVelocity getVelocity(BodyId id) const;
    void setLinearVelocity(BodyId id, b2Vec2 value);
    void setAngularVelocity(BodyId id, float value);
    void enable(BodyId id);
    void disable(BodyId id);

    // Box2D builds target joints as motor joints, so the simulation remembers which motor joints are target joints.
    [[nodiscard]] bool isTargetJoint(std::uint64_t joint) const noexcept {
        return targetJoints.contains(joint);
    }

    // The friction of a joint with what its motor holds meanwhile, or null for a joint without friction.
    [[nodiscard]] const Joints2D::Friction* findFriction(std::uint64_t joint) const noexcept;
    void keepFriction(const Joints2D::Friction& friction);
    void forgetFriction(std::uint64_t joint);

    // Turns the open side of every one-way platform with its body before a step, so the pre-solve callback reads it without touching Box2D, lists the parts that stand on the platforms and counts down the bodies that drop through platforms.
    void prepareOneWayPlatforms(float deltaSeconds);

    // Destroys the joints whose force or torque passed their break limits in a sub-step of the last step, which Box2D reports in the order of their ids, and forgets the target joints that are gone.
    void breakJoints();

    // Follows the switches of a body for the events that Box2D has none of, the contacts that continue and the sleep. A body starts as `awake` tells, so a new body reports that it woke in its first step.
    void followEvents(BodyId id, const Body2D::Events& events, bool awake);
    void unfollowEvents(BodyId id);

    // Lists the bodies whose sleep changed since the end of the step before.
    void collectSleepChanges();
    void readPersists(std::vector<Contact>& contacts) const;
    void updatePreSolve();

    // Wakes a body and what a change of it reaches, the bodies that touch it or hang from it.
    void wakeAround(b2BodyId body);
    static bool wakePart(b2ShapeId shape, void* context);

    // The parts that an overlap of the bounds of parts finds, read in the space it asks for.
    struct PartSearch {
        std::vector<Part>* parts = nullptr;
        Space space = Space::World;
        float scale = 1.0F;
    };

    static bool addPart(b2ShapeId shape, void* context);

    b2WorldId world{};
    b2BodyId ground{};
    WorldSettings2D settings;
    int parallelThreshold;
    float lastStep = 0.0F;
    std::unique_ptr<StepTasks2D> tasks;
    ContactHandler* handler = nullptr;
    ContactFilter2D contactFilter;
    // The queries of areas reuse the storage of `queries`, which only the thread that steps the world touches.
    mutable Queries2D queries;
    std::vector<Break> breaks;

    // The bodies that report the contacts that continue and their sleep, in the order of their ids, and those whose sleep the last step changed.
    std::vector<BodyId> persistingBodies;
    std::vector<SleepWatch> sleepWatches;
    std::vector<BodyId> wokenBodies;
    std::vector<BodyId> sleepingBodies;
    std::vector<b2JointId> wokenJoints;

    // The hashes read the bodies in the order of their ids and the parts and joints of each body into these, on the thread that steps the world.
    mutable std::vector<std::uint64_t> hashedBodies;
    mutable std::vector<b2ShapeId> hashedParts;
    mutable std::vector<b2JointId> hashedJoints;

    // The parts of the compounds, those of the one-way platforms and the target joints, which every save and restore reads into the same storage.
    mutable std::vector<ChildPart> childParts;
    mutable std::vector<PlatformPart> platformParts;
    mutable std::vector<JointId> savedJoints;

    // The pre-solve callback of Box2D reads these and the contact handler while the world steps, maybe on several threads, so they only change between steps.
    std::unordered_map<std::uint64_t, OneWayPlatform> oneWayShapes;
    std::vector<DroppingBody> droppingBodies;
    std::vector<HeldVelocity> heldVelocities;
    std::unordered_map<std::uint64_t, BodyShape> bodyShapes;

    // The bodies made with fast rotation, which Box2D does not report.
    std::unordered_set<std::uint64_t> fastBodies;
    std::unordered_set<std::uint64_t> targetJoints;

    // The joints with friction, sorted by their ids.
    std::vector<Joints2D::Friction> frictions;
    mutable std::vector<Joints2D::Friction> savedFrictions;
};

} // namespace haylen::physics2d::box2d
