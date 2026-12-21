#pragma once

#include <box2d/box2d.h>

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
#include "2d/physics/box2d/Queries2D.hpp"
#include "2d/physics/box2d/StepTasks2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"

namespace haylen::physics2d::box2d {

// A 2D world of Box2D, which keeps its bodies in meters and converts every value with the pixels per meter of its settings. The ids of bodies and joints are the stored ids of Box2D, and the parts of a body are its shapes. Box2D joins every joint to two bodies, so the simulation holds a static body without parts, its ground, which every joint to the world takes as its first Box2D body and which no caller sees.
class Simulation2D final : public physics2d::Simulation2D {
  public:
    // A world of more than one thread steps on its threads only while this many bodies are awake, because below it waking the workers costs more than they save.
    static constexpr int kParallelBodies = 1000;

    // One-way platforms keep contacts whose normal leans at least this much toward their direction. A body starts standing on one only when it is at most `kOneWayDepth` meters inside it, or reached that depth within the step, so a body that rises halfway through falls back instead of popping up. A body that stands on one keeps standing however deep a fast landing left it, while the solver pushes it out.
    static constexpr float kOneWayThreshold = 0.5F;
    static constexpr float kOneWayDepth = 0.02F;

    // The open side of a one-way platform in the space of its body, and in the world as the last step began.
    struct OneWayPlatform {
        math::Vec2 direction{};
        math::Vec2 worldDirection{};
    };

    // Throws `std::runtime_error` when Box2D holds too many worlds already.
    Simulation2D(const WorldSettings2D& settings, core::JobSystem* jobs);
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
    [[nodiscard]] bool getBodyFlag(BodyId id, BodyFlag which) const override;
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
        return droppingBodies.contains(id);
    }
    [[nodiscard]] const BodyShape& getBodyShape(BodyId id) const override {
        return bodyShapes.at(id);
    }
    void setBodyShape(BodyId id, const BodyShape& value) override;
    void addChild(BodyId id, const std::shared_ptr<const CollisionShape2D>& compound) override;
    void removeChild(BodyId id, const std::shared_ptr<const CollisionShape2D>& compound, std::size_t index) override;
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

    // Whether a part asks Box2D for the pre-solve callback, which one-way platforms and the contact handler need.
    [[nodiscard]] bool needsPreSolve(bool oneWay) const noexcept {
        return oneWay || handler != nullptr;
    }

  private:
    friend class BodyParts2D;
    friend class Joints2D;

    // Box2D builds target joints as motor joints, so the simulation remembers which motor joints are target joints.
    [[nodiscard]] bool isTargetJoint(std::uint64_t joint) const noexcept {
        return targetJoints.contains(joint);
    }

    // Turns the open side of every one-way platform with its body before a step, so the pre-solve callback reads it without touching Box2D, lists the parts that stand on the platforms and counts down the bodies that drop through platforms.
    void prepareOneWayPlatforms(float deltaSeconds);

    // Destroys the joints whose force or torque passed their break limits in a sub-step of the last step, which Box2D reports in the order of their ids, and forgets the target joints that are gone.
    void breakJoints();
    void updatePreSolve();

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
    float lastStep = 0.0F;
    std::unique_ptr<StepTasks2D> tasks;
    ContactHandler* handler = nullptr;
    ContactFilter2D contactFilter;
    // The queries of areas reuse the storage of `queries`, which only the thread that steps the world touches.
    mutable Queries2D queries;
    std::vector<Break> breaks;

    // The state hash reads the bodies in the order of their ids and the joints of each body into these, on the thread that steps the world.
    mutable std::vector<std::uint64_t> hashedBodies;
    mutable std::vector<b2JointId> hashedJoints;

    // The pre-solve callback of Box2D reads these and the contact handler while the world steps, maybe on several threads, so they only change between steps.
    std::unordered_map<std::uint64_t, OneWayPlatform> oneWayShapes;
    std::unordered_map<std::uint64_t, float> droppingBodies;
    std::unordered_map<std::uint64_t, BodyShape> bodyShapes;

    // The bodies made with fast rotation, which Box2D does not report.
    std::unordered_set<std::uint64_t> fastBodies;
    std::unordered_set<std::uint64_t> targetJoints;
};

} // namespace haylen::physics2d::box2d
