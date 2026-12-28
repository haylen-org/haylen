#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/Shape/MutableCompoundShape.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <memory>
#include <optional>
#include <vector>

#include "3d/physics/jolt/ContactFilter3D.hpp"
#include "3d/physics/jolt/ContactRecorder3D.hpp"
#include "3d/physics/jolt/Joints3D.hpp"
#include "3d/physics/jolt/Layers3D.hpp"
#include "3d/physics/jolt/Queries3D.hpp"
#include "3d/physics/jolt/SoftBodies3D.hpp"
#include "3d/physics/jolt/StartVelocities3D.hpp"
#include "3d/physics/jolt/StepAllocator3D.hpp"
#include "3d/physics/jolt/StepJobs3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/3d/physics/WorldSettings3D.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics3d::jolt {

class DynamicCharacter3D;
class StateReader3D;
class VirtualCharacter3D;

// The simulation of a world by a physics system of Jolt. Every body may change its type, so each one keeps the motion of a moving body, and the id of a body is the id of Jolt with its sequence.
class Simulation3D final : public physics3d::Simulation3D {
  public:
    // A world steps on its threads only while this many rigid bodies or the vertices of this many soft bodies are awake, because below it waking the workers costs more than they save.
    static constexpr JPH::uint kParallelBodies = 1000;
    static constexpr std::size_t kParallelSoftVertices = 1000;

    Simulation3D(const WorldSettings3D& settings, core::JobSystem* jobSystem);
    ~Simulation3D() override;

    [[nodiscard]] StepReport step(float deltaSeconds) override;
    [[nodiscard]] std::span<const Event> getEvents() const noexcept override;
    void setContactHandler(ContactHandler* handler) override;
    void configure(const WorldSettings3D& settings) override;
    [[nodiscard]] WorldStats3D getStats() const override;
    void drawDebug(const debug::DebugDrawClient& target) override;
    void shiftOrigin(math::Vec3 offset) override;
    [[nodiscard]] std::uint64_t computeStateHash() const override;
    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte> bytes) override;
    [[nodiscard]] std::uint64_t computeLayoutHash() const override;

    [[nodiscard]] std::optional<BodyId> addBody(const Body3D::Options& options) override;
    void destroyBody(BodyId id) override;
    [[nodiscard]] bool isBodyValid(BodyId id) const noexcept override;
    [[nodiscard]] BodyOwner getBodyOwner(BodyId id) const noexcept override;
    void setBodyOwner(BodyId id, BodyOwner owner) override;
    [[nodiscard]] std::size_t getBodySlot(BodyId id) const noexcept override;
    [[nodiscard]] Body3D::Type getBodyType(BodyId id) const override;
    void setBodyType(BodyId id, Body3D::Type value) override;
    [[nodiscard]] Body3D::MotionQuality getMotionQuality(BodyId id) const override;
    void setMotionQuality(BodyId id, Body3D::MotionQuality value) override;
    [[nodiscard]] Body3D::MotionLocks getMotionLocks(BodyId id) const override;
    void setMotionLocks(BodyId id, const Body3D::MotionLocks& value) override;
    [[nodiscard]] Body3D::Transform getBodyTransform(BodyId id) const override;
    void setBodyTransform(BodyId id, const Body3D::Transform& value) override;
    void moveBody(BodyId id, const Body3D::Transform& target, float seconds) override;
    void readBodyTransforms(std::span<const BodyId> ids, std::span<float> values) const override;
    void writeBodyTransforms(std::span<const BodyId> ids, std::span<const float> values) override;
    [[nodiscard]] math::Vec3 getBodyVector(BodyId id, Body3D::Vector which) const override;
    void setBodyVector(BodyId id, Body3D::Vector which, math::Vec3 value) override;
    [[nodiscard]] float getBodyValue(BodyId id, Body3D::Value which) const override;
    void setBodyValue(BodyId id, Body3D::Value which, float value) override;
    [[nodiscard]] bool hasBodyFlag(BodyId id, Body3D::Flag which) const override;
    void setBodyFlag(BodyId id, Body3D::Flag which, bool value) override;
    [[nodiscard]] Body3D::CombineRule getCombineRule(BodyId id, Body3D::Material which) const override;
    void setCombineRule(BodyId id, Body3D::Material which, Body3D::CombineRule value) override;
    void resetMass(BodyId id) override;
    [[nodiscard]] math::Vec3 getVelocityAt(BodyId id, math::Vec3 point) const override;
    [[nodiscard]] math::Mat3 getBodyInverseInertia(BodyId id) const override;
    void pushBody(BodyId id, Body3D::Push which, math::Vec3 value, std::optional<math::Vec3> point, bool wake) override;
    [[nodiscard]] math::Box3D getBodyBounds(BodyId id) const override;
    bool applyBuoyancy(BodyId id, const Body3D::Water& water, math::Vec3 gravity, float deltaSeconds, bool wake) override;
    [[nodiscard]] Forces takeBodyForces(BodyId id) override;
    void addIgnoredPair(BodyId first, BodyId second) override;
    void removeIgnoredPair(BodyId first, BodyId second) override;
    void readJointRows(BodyId body, std::vector<JointRow>& rows) const override;
    void markJointSolved(JointId id, const Forces& load) override;
    [[nodiscard]] std::shared_ptr<const physics3d::CollisionShape3D> getBodyShape(BodyId id) const override;
    void setBodyShape(BodyId id, const std::shared_ptr<const physics3d::CollisionShape3D>& value, const std::optional<math::Box3D>& changed) override;
    [[nodiscard]] Body3D::Events getBodyEvents(BodyId id) const override;
    void setBodyEvents(BodyId id, const Body3D::Events& value) override;
    [[nodiscard]] CollisionFilter3D getBodyFilter(BodyId id) const override;
    void setBodyFilter(BodyId id, const CollisionFilter3D& value) override;
    [[nodiscard]] std::size_t getChildCount(BodyId id) const override;
    std::size_t addChild(BodyId id, const physics3d::CollisionShape3D::Child& child) override;
    void removeChild(BodyId id, std::size_t index) override;
    void setChildTransform(BodyId id, std::size_t index, const Body3D::Transform& value) override;
    [[nodiscard]] std::optional<SoftBodyId> addSoftBody(const SoftBody3D::Options& options) override;
    void destroySoftBody(SoftBodyId id) override;
    [[nodiscard]] bool isSoftBodyValid(SoftBodyId id) const noexcept override;
    [[nodiscard]] std::shared_ptr<const physics3d::SoftBodyShape3D> getSoftBodyShape(SoftBodyId id) const override;
    [[nodiscard]] math::Box3D getSoftBodyBounds(SoftBodyId id) const override;
    [[nodiscard]] bool isSoftBodyAwake(SoftBodyId id) const override;
    void setSoftBodyAwake(SoftBodyId id, bool value) override;
    [[nodiscard]] int getSoftBodyIterations(SoftBodyId id) const override;
    void setSoftBodyIterations(SoftBodyId id, int value) override;
    [[nodiscard]] float getSoftBodyValue(SoftBodyId id, SoftBody3D::Value which) const override;
    void setSoftBodyValue(SoftBodyId id, SoftBody3D::Value which, float value) override;
    [[nodiscard]] CollisionFilter3D getSoftBodyFilter(SoftBodyId id) const override;
    void setSoftBodyFilter(SoftBodyId id, const CollisionFilter3D& value) override;
    void readSoftBodyVertices(SoftBodyId id, SoftBody3D::VertexData which, std::span<float> values) const override;
    void writeSoftBodyVelocities(SoftBodyId id, std::span<const float> values) override;
    [[nodiscard]] bool isSoftBodyVertexPinned(SoftBodyId id, std::uint32_t vertex) const override;
    void setSoftBodyVertexPinned(SoftBodyId id, std::uint32_t vertex, bool value) override;
    void moveSoftBodyVertex(SoftBodyId id, std::uint32_t vertex, math::Vec3 target, float seconds) override;
    void blowSoftBody(SoftBodyId id, math::Vec3 air, float drag, bool acceleration, float deltaSeconds) override;
    void skinSoftBody(SoftBodyId id, std::span<const math::Mat4> matrices, bool hard) override;
    void collectSoftBodies(const math::Box3D& box, std::uint32_t mask, std::vector<SoftBodyId>& ids) const override;

    void collectActiveBodies(std::vector<BodyId>& ids) const override;
    void collectBodies(std::vector<BodyId>& ids) const override;
    void collectJoints(std::vector<JointId>& ids) const override;
    [[nodiscard]] std::unique_ptr<CharacterMotion3D> createCharacter(const Character3D::Options& options) override;
    [[nodiscard]] std::unique_ptr<RigidCharacterMotion3D> createRigidCharacter(const RigidCharacter3D::Options& options) override;
    [[nodiscard]] std::unique_ptr<WheeledVehicleMotion3D> createWheeledVehicle(BodyId chassis, const WheeledVehicle3D::Options& options) override;
    [[nodiscard]] std::unique_ptr<TrackedVehicleMotion3D> createTrackedVehicle(BodyId chassis, const TrackedVehicle3D::Options& options) override;

    [[nodiscard]] math::Box3D getBounds() const override;
    [[nodiscard]] std::optional<Hit> castRay(const math::Ray3D& ray, Collect collect, const QueryFilter& filter) const override;
    void castRayAll(const math::Ray3D& ray, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    [[nodiscard]] std::optional<Hit> castShape(const physics3d::CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, Collect collect, const QueryFilter& filter) const override;
    void castShapeAll(const physics3d::CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    void collideShape(const physics3d::CollisionShape3D& shape, const Body3D::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    void collideContacts(const physics3d::CollisionShape3D& shape, const Body3D::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    void queryPoint(math::Vec3 point, const QueryFilter& filter, std::vector<BodyId>& bodies) const override;
    void querySphere(const math::Sphere3D& sphere, const QueryFilter& filter, std::vector<BodyId>& bodies) const override;
    void queryBox(const math::Box3D& box, const QueryFilter& filter, std::vector<BodyId>& bodies) const override;

    [[nodiscard]] JointId addJoint(Joint3D::Type type, BodyId first, std::optional<BodyId> second, const Joint3D::Options& options) override;
    void destroyJoint(JointId id) override;
    [[nodiscard]] bool isJointValid(JointId id) const noexcept override;
    [[nodiscard]] Joint3D::Type getJointType(JointId id) const override;
    [[nodiscard]] std::pair<BodyId, std::optional<BodyId>> getJointBodies(JointId id) const override;
    [[nodiscard]] bool isJointEnabled(JointId id) const override;
    void setJointEnabled(JointId id, bool value) override;
    [[nodiscard]] int getJointPriority(JointId id) const override;
    void setJointPriority(JointId id, int value) override;
    [[nodiscard]] Joint3D::Load getJointLoad(JointId id) const override;
    [[nodiscard]] float getJointValue(JointId id, Joint3D::Value which) const override;
    void setJointValue(JointId id, Joint3D::Value which, float value) override;
    void setJointLimits(JointId id, float lower, float upper) override;
    [[nodiscard]] Joint3D::Spring getLimitSpring(JointId id) const override;
    void setLimitSpring(JointId id, const Joint3D::Spring& value) override;
    [[nodiscard]] Joint3D::Motor getJointMotor(JointId id, Joint3D::MotorSlot slot) const override;
    void setJointMotor(JointId id, Joint3D::MotorSlot slot, const Joint3D::Motor& value) override;
    [[nodiscard]] math::Quat getTargetRotation(JointId id) const override;
    void setTargetRotation(JointId id, const math::Quat& value) override;
    [[nodiscard]] math::Vec3 getTargetAngularVelocity(JointId id) const override;
    void setTargetAngularVelocity(JointId id, math::Vec3 value) override;
    [[nodiscard]] Joint3D::AxisSettings getJointAxis(JointId id, Joint3D::Axis axis) const override;
    void setJointAxis(JointId id, Joint3D::Axis axis, const Joint3D::AxisSettings& value) override;

    // The physics system, which the bodies, shapes and constraints of the world live in.
    [[nodiscard]] JPH::PhysicsSystem& getSystem() noexcept {
        return system;
    }

    // The layers of the bodies, which the filters of queries read.
    [[nodiscard]] Layers3D& getLayers() noexcept {
        return layers;
    }

    // A body that a character made in the physics system joins the bodies of the simulation with the shape it took, the mass it was given and the events and materials that a body starts with, and leaves them before the character takes it out of the physics system.
    void adoptCharacterBody(const JPH::BodyID& id, std::shared_ptr<const physics3d::CollisionShape3D> shape, std::optional<float> mass);
    void setCharacterBodyShape(BodyId id, std::shared_ptr<const physics3d::CollisionShape3D> shape);
    void releaseCharacterBody(BodyId id);

    // The characters of the simulation in the order they joined, which its states save after the system.
    void joinCharacter(VirtualCharacter3D& character);
    void leaveCharacter(VirtualCharacter3D& character);
    void joinCharacter(DynamicCharacter3D& character);
    void leaveCharacter(DynamicCharacter3D& character);

  private:
    // The mass, inertia and center of mass that the app set in place of those of the shape of a body.
    struct Mass {
        std::optional<float> mass;
        std::optional<math::Vec3> inertia;
        std::optional<math::Vec3> centerOfMass;
    };

    // What a body keeps beside its body of Jolt.
    struct Record {
        std::shared_ptr<const physics3d::CollisionShape3D> shape;
        Mass given;
        BodyOwner owner = BodyOwner::World;
    };

    static constexpr std::size_t kMegabyte = std::size_t{1} << 20;

    // The bytes that a step keeps for each contact beside the contact itself, its place in the buffer, its links in the islands and its places in the split of a large island, and the bytes it keeps for each active body, in its islands and their statistics.
    static constexpr std::size_t kContactBytes = 32;
    static constexpr std::size_t kBodyBytes = 64;

    // The temporary memory that a step of a world with these limits works in: Jolt lays out a constraint of the largest kind for every contact that the world may solve, the pairs of bodies it checks at once and the islands of the active bodies.
    [[nodiscard]] static std::size_t getStepMemory(const WorldSettings3D& settings);

    [[nodiscard]] JPH::Body& getBody(BodyId id) const;
    [[nodiscard]] Record& getRecord(BodyId id);
    [[nodiscard]] const Record& getRecord(BodyId id) const;

    // The shape the body of Jolt takes: the shape of the record, wrapped to move its center of mass when one was set.
    [[nodiscard]] JPH::RefConst<JPH::Shape> getJoltShape(const Record& record) const;

    // The mass properties of the shape with the mass and inertia that were set.
    [[nodiscard]] static JPH::MassProperties getMass(const Mass& given, const JPH::Shape& shape);

    void wake(BodyId id);

    // The space where bodies may rest on a body that sleeps or never moves, or none for a body that holds up nothing by itself.
    [[nodiscard]] std::optional<JPH::AABox> getReach(BodyId id) const;
    void wakeInside(const std::optional<JPH::AABox>& reach);

    // The space in the world where bodies may rest on the part of a body inside a box in its space.
    [[nodiscard]] JPH::AABox getPartReach(BodyId id, const math::Box3D& part) const;

    // Wakes the bodies around a body that changed, since Jolt lets a sleeping body hang where its support went, from the reach that the body had before the change.
    void wakeAround(BodyId id, const std::optional<JPH::AABox>& before);
    void placeBody(BodyId id, const JPH::RVec3& position, const JPH::Quat& rotation);

    // Gives the body its settings of the state and brings it into the simulation or takes it out as the state had it, with its own state when it stood outside.
    void restoreBody(const JPH::BodyID& id, StateReader3D& reader);
    void restoreSettings(JPH::Body& body, StateReader3D& reader);

    // Gives a dynamic body the mass of its record and shape, with its locks, and drops the velocities along the locked axes.
    void applyMass(BodyId id);

    // Gives the body the shape of its record, keeping where its shape is in the world, and its mass.
    void applyShape(BodyId id);

    [[nodiscard]] const JPH::MutableCompoundShape& getCompound(BodyId id) const;
    [[nodiscard]] std::vector<physics3d::CollisionShape3D::Child> copyChildren(BodyId id) const;

    // Gives the body a changed copy of its compound with the children of the copy. A change never touches the compound that the body has, which the states and the app share.
    void placeCompound(BodyId id, JPH::MutableCompoundShape& compound, std::vector<physics3d::CollisionShape3D::Child> children);

    [[nodiscard]] static JPH::EMotionType toJolt(Body3D::Type value) noexcept;
    [[nodiscard]] static JPH::EAllowedDOFs toJolt(const Body3D::MotionLocks& value) noexcept;
    [[nodiscard]] static Body3D::MotionLocks fromJolt(JPH::EAllowedDOFs value) noexcept;
    [[nodiscard]] JPH::EActivation activationOf(BodyId id) const;

    // Gives the body the layer of its filter in the part of the broad phase that its type and sensor take.
    void applyLayer(BodyId id, const CollisionFilter3D& filter);
    [[nodiscard]] static Layers3D::Part partOf(Body3D::Type type, bool sensor) noexcept;

    Layers3D layers;
    JPH::PhysicsSystem system;
    StepAllocator3D allocator;
    std::shared_ptr<StepJobs3D> jobs;
    std::vector<Record> records;
    ContactFilter3D contacts;
    StartVelocities3D velocities;
    ContactRecorder3D recorder;
    Joints3D joints{system, contacts};
    Queries3D queries{system, layers};
    SoftBodies3D softBodies{system, layers, allocator};

    // The virtual characters of the world, which block each other, and the characters that save their state.
    JPH::CharacterVsCharacterCollisionSimple characters;
    std::vector<VirtualCharacter3D*> virtualCharacters;
    std::vector<DynamicCharacter3D*> dynamicCharacters;

    // The ids of the bodies, which the hash of the layout and the list of the bodies reuse.
    mutable JPH::BodyIDVector layoutBodies;
    int collisionSteps = 1;
    float subStep = 0.0F;
    int stepThreads = 0;
    float stepMilliseconds = 0.0F;
};

} // namespace haylen::physics3d::jolt
