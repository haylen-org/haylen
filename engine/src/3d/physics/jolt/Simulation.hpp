#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/Shape/MutableCompoundShape.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <memory>
#include <optional>
#include <vector>

#include "3d/physics/jolt/ContactFilter.hpp"
#include "3d/physics/jolt/ContactRecorder3D.hpp"
#include "3d/physics/jolt/Joints.hpp"
#include "3d/physics/jolt/Layers.hpp"
#include "3d/physics/jolt/Queries3D.hpp"
#include "3d/physics/jolt/SoftBodies3D.hpp"
#include "3d/physics/jolt/StartVelocities3D.hpp"
#include "3d/physics/jolt/StepAllocator.hpp"
#include "3d/physics/jolt/StepJobs.hpp"
#include "haylen/3d/physics/Simulation.hpp"
#include "haylen/3d/physics/WorldSettings.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics3d::jolt {

class StateReader3D;
class VirtualCharacter3D;

// The simulation of a world by a physics system of Jolt. Every body may change its type, so each one keeps the motion of a moving body, and the id of a body is the id of Jolt with its sequence.
class Simulation final : public physics3d::Simulation {
  public:
    // A world steps on its threads only while this many rigid bodies or the vertices of this many soft bodies are awake, because below it waking the workers costs more than they save.
    static constexpr JPH::uint kParallelBodies = 1000;
    static constexpr std::size_t kParallelSoftVertices = 1000;

    Simulation(const WorldSettings& settings, core::JobSystem* jobSystem);
    ~Simulation() override;

    [[nodiscard]] StepReport step(float deltaSeconds) override;
    [[nodiscard]] std::span<const Event> getEvents() const noexcept override;
    void setContactHandler(ContactHandler* handler) override;
    void configure(const WorldSettings& settings) override;
    [[nodiscard]] WorldStats getStats() const override;
    void drawDebug(const debug::DebugDrawClient& target) override;
    void shiftOrigin(math::Vec3 offset) override;
    [[nodiscard]] std::uint64_t computeStateHash() const override;
    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte> bytes) override;
    [[nodiscard]] std::uint64_t computeLayoutHash() const override;

    [[nodiscard]] std::optional<BodyId> addBody(const Body::Options& options) override;
    void destroyBody(BodyId id) override;
    [[nodiscard]] bool isBodyValid(BodyId id) const noexcept override;
    [[nodiscard]] BodyOwner getBodyOwner(BodyId id) const noexcept override;
    void setBodyOwner(BodyId id, BodyOwner owner) override;
    [[nodiscard]] std::size_t getBodySlot(BodyId id) const noexcept override;
    [[nodiscard]] Body::Type getBodyType(BodyId id) const override;
    void setBodyType(BodyId id, Body::Type value) override;
    [[nodiscard]] Body::MotionQuality getMotionQuality(BodyId id) const override;
    void setMotionQuality(BodyId id, Body::MotionQuality value) override;
    [[nodiscard]] Body::MotionLocks getMotionLocks(BodyId id) const override;
    void setMotionLocks(BodyId id, const Body::MotionLocks& value) override;
    [[nodiscard]] Body::Transform getBodyTransform(BodyId id) const override;
    void setBodyTransform(BodyId id, const Body::Transform& value) override;
    void moveBody(BodyId id, const Body::Transform& target, float seconds) override;
    void readBodyTransforms(std::span<const BodyId> ids, std::span<float> values) const override;
    void writeBodyTransforms(std::span<const BodyId> ids, std::span<const float> values) override;
    [[nodiscard]] math::Vec3 getBodyVector(BodyId id, Body::Vector which) const override;
    void setBodyVector(BodyId id, Body::Vector which, math::Vec3 value) override;
    [[nodiscard]] float getBodyValue(BodyId id, Body::Value which) const override;
    void setBodyValue(BodyId id, Body::Value which, float value) override;
    [[nodiscard]] bool hasBodyFlag(BodyId id, Body::Flag which) const override;
    void setBodyFlag(BodyId id, Body::Flag which, bool value) override;
    [[nodiscard]] Body::CombineRule getCombineRule(BodyId id, Body::Material which) const override;
    void setCombineRule(BodyId id, Body::Material which, Body::CombineRule value) override;
    void resetMass(BodyId id) override;
    [[nodiscard]] math::Vec3 getVelocityAt(BodyId id, math::Vec3 point) const override;
    [[nodiscard]] math::Mat3 getBodyInverseInertia(BodyId id) const override;
    void pushBody(BodyId id, Body::Push which, math::Vec3 value, std::optional<math::Vec3> point, bool wake) override;
    [[nodiscard]] math::Box3D getBodyBounds(BodyId id) const override;
    bool applyBuoyancy(BodyId id, const Body::Water& water, math::Vec3 gravity, float deltaSeconds, bool wake) override;
    [[nodiscard]] Forces takeBodyForces(BodyId id) override;
    void addIgnoredPair(BodyId first, BodyId second) override;
    void removeIgnoredPair(BodyId first, BodyId second) override;
    void readJointRows(BodyId body, std::vector<JointRow>& rows) const override;
    void markJointSolved(JointId id, const Forces& load) override;
    [[nodiscard]] std::shared_ptr<const physics3d::CollisionShape3D> getBodyShape(BodyId id) const override;
    void setBodyShape(BodyId id, const std::shared_ptr<const physics3d::CollisionShape3D>& value, const std::optional<math::Box3D>& changed) override;
    [[nodiscard]] Body::Events getBodyEvents(BodyId id) const override;
    void setBodyEvents(BodyId id, const Body::Events& value) override;
    [[nodiscard]] CollisionFilter getBodyFilter(BodyId id) const override;
    void setBodyFilter(BodyId id, const CollisionFilter& value) override;
    [[nodiscard]] std::size_t getChildCount(BodyId id) const override;
    std::size_t addChild(BodyId id, const physics3d::CollisionShape3D::Child& child) override;
    void removeChild(BodyId id, std::size_t index) override;
    void setChildTransform(BodyId id, std::size_t index, const Body::Transform& value) override;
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
    [[nodiscard]] CollisionFilter getSoftBodyFilter(SoftBodyId id) const override;
    void setSoftBodyFilter(SoftBodyId id, const CollisionFilter& value) override;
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
    [[nodiscard]] std::optional<Hit> castShape(const physics3d::CollisionShape3D& shape, const Body::Transform& start, math::Vec3 motion, Collect collect, const QueryFilter& filter) const override;
    void castShapeAll(const physics3d::CollisionShape3D& shape, const Body::Transform& start, math::Vec3 motion, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    void collideShape(const physics3d::CollisionShape3D& shape, const Body::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    void collideContacts(const physics3d::CollisionShape3D& shape, const Body::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    void collidePoint(math::Vec3 point, const QueryFilter& filter, std::vector<BodyId>& bodies) const override;
    void collideSphere(const math::Sphere3D& sphere, const QueryFilter& filter, std::vector<BodyId>& bodies) const override;
    void overlapBounds(const math::Box3D& box, const QueryFilter& filter, std::vector<BodyId>& bodies) const override;

    [[nodiscard]] JointId addJoint(Joint::Type type, BodyId first, std::optional<BodyId> second, const Joint::Options& options) override;
    void destroyJoint(JointId id) override;
    [[nodiscard]] bool isJointValid(JointId id) const noexcept override;
    [[nodiscard]] Joint::Type getJointType(JointId id) const override;
    [[nodiscard]] std::pair<BodyId, std::optional<BodyId>> getJointBodies(JointId id) const override;
    [[nodiscard]] bool isJointEnabled(JointId id) const override;
    void setJointEnabled(JointId id, bool value) override;
    [[nodiscard]] int getJointPriority(JointId id) const override;
    void setJointPriority(JointId id, int value) override;
    [[nodiscard]] Joint::Load getJointLoad(JointId id) const override;
    [[nodiscard]] float getJointValue(JointId id, Joint::Value which) const override;
    void setJointValue(JointId id, Joint::Value which, float value) override;
    void setJointLimits(JointId id, float lower, float upper) override;
    [[nodiscard]] Joint::Spring getLimitSpring(JointId id) const override;
    void setLimitSpring(JointId id, const Joint::Spring& value) override;
    [[nodiscard]] Joint::Motor getJointMotor(JointId id, Joint::MotorSlot slot) const override;
    void setJointMotor(JointId id, Joint::MotorSlot slot, const Joint::Motor& value) override;
    [[nodiscard]] math::Quat getTargetRotation(JointId id) const override;
    void setTargetRotation(JointId id, const math::Quat& value) override;
    [[nodiscard]] math::Vec3 getTargetAngularVelocity(JointId id) const override;
    void setTargetAngularVelocity(JointId id, math::Vec3 value) override;
    [[nodiscard]] Joint::AxisSettings getJointAxis(JointId id, Joint::Axis axis) const override;
    void setJointAxis(JointId id, Joint::Axis axis, const Joint::AxisSettings& value) override;

    // The physics system, which the bodies, shapes and constraints of the world live in.
    [[nodiscard]] JPH::PhysicsSystem& getSystem() noexcept {
        return system;
    }

    // The layers of the bodies, which the filters of queries read.
    [[nodiscard]] Layers& getLayers() noexcept {
        return layers;
    }

    // A body that a character made in the physics system joins the bodies of the simulation with the shape it took, the mass it was given and the events and materials that a body starts with, and leaves them before the character takes it out of the physics system.
    void adoptCharacterBody(const JPH::BodyID& id, std::shared_ptr<const physics3d::CollisionShape3D> shape, std::optional<float> mass);
    void setCharacterBodyShape(BodyId id, std::shared_ptr<const physics3d::CollisionShape3D> shape);
    void releaseCharacterBody(BodyId id);

    // The virtual characters of the simulation in the order they joined, which its states save after the system.
    void joinCharacter(VirtualCharacter3D& character);
    void leaveCharacter(VirtualCharacter3D& character);

  private:
    // What a body keeps beside its body of Jolt: the shape it took, its own copy of a mutable compound with the children it holds, and the mass, inertia and center of mass that were set.
    struct Record {
        std::shared_ptr<const physics3d::CollisionShape3D> shape;
        JPH::Ref<JPH::MutableCompoundShape> compound;
        std::vector<physics3d::CollisionShape3D::Child> children;
        std::optional<float> mass;
        std::optional<math::Vec3> inertia;
        std::optional<math::Vec3> centerOfMass;
        BodyOwner owner = BodyOwner::World;
    };

    static constexpr std::size_t kMegabyte = std::size_t{1} << 20;

    // The bytes that a step keeps for each contact beside the contact itself, its place in the buffer, its links in the islands and its places in the split of a large island, and the bytes it keeps for each active body, in its islands and their statistics.
    static constexpr std::size_t kContactBytes = 32;
    static constexpr std::size_t kBodyBytes = 64;

    // The temporary memory that a step of a world with these limits works in: Jolt lays out a constraint of the largest kind for every contact that the world may solve, the pairs of bodies it checks at once and the islands of the active bodies.
    [[nodiscard]] static std::size_t getStepMemory(const WorldSettings& settings);

    [[nodiscard]] JPH::Body& getBody(BodyId id) const;
    [[nodiscard]] Record& getRecord(BodyId id);
    [[nodiscard]] const Record& getRecord(BodyId id) const;

    // The shape the body of Jolt takes: the shape of the record, wrapped to move its center of mass when one was set.
    [[nodiscard]] JPH::RefConst<JPH::Shape> getJoltShape(const Record& record) const;

    // The mass properties of the shape with the mass and inertia of the record.
    [[nodiscard]] static JPH::MassProperties getMass(const Record& record, const JPH::Shape& shape);

    void wake(BodyId id);

    // The space where bodies may rest on a body that sleeps or never moves, or none for a body that holds up nothing by itself.
    [[nodiscard]] std::optional<JPH::AABox> getReach(BodyId id) const;
    void wakeInside(const std::optional<JPH::AABox>& reach);

    // The space in the world where bodies may rest on the part of a body inside a box in its space.
    [[nodiscard]] JPH::AABox getPartReach(BodyId id, const math::Box3D& part) const;

    // Wakes the bodies around a body that changed, since Jolt lets a sleeping body hang where its support went, from the reach that the body had before the change.
    void wakeAround(BodyId id, const std::optional<JPH::AABox>& before);
    void placeBody(BodyId id, const JPH::RVec3& position, const JPH::Quat& rotation);

    // Brings the body into the simulation or takes it out as the state had it, with its own state when it stood outside.
    void restoreEnabled(const JPH::BodyID& id, StateReader3D& reader);

    // Gives a dynamic body the mass of its record and shape, with its locks, and drops the velocities along the locked axes.
    void applyMass(BodyId id);

    // Gives the body the shape of its record, keeping where its shape is in the world, and its mass.
    void applyShape(BodyId id);

    // A mutable compound becomes the own copy of the body, and every other shape is shared.
    void takeShape(Record& record, const std::shared_ptr<const physics3d::CollisionShape3D>& shape) const;

    [[nodiscard]] static std::shared_ptr<const physics3d::CollisionShape3D> makeCompoundShape(const Record& record);

    // Tells Jolt that the own compound of a body changed, and remakes the shape of the engine that reports it.
    void changeCompound(BodyId id, JPH::Vec3 previousCenter);

    [[nodiscard]] static JPH::EMotionType toJolt(Body::Type value) noexcept;
    [[nodiscard]] static JPH::EAllowedDOFs toJolt(const Body::MotionLocks& value) noexcept;
    [[nodiscard]] static Body::MotionLocks fromJolt(JPH::EAllowedDOFs value) noexcept;
    [[nodiscard]] JPH::EActivation activationOf(BodyId id) const;

    // Gives the body the layer of its filter in the part of the broad phase that its type and sensor take.
    void applyLayer(BodyId id, const CollisionFilter& filter);
    [[nodiscard]] static Layers::Part partOf(Body::Type type, bool sensor) noexcept;

    Layers layers;
    JPH::PhysicsSystem system;
    StepAllocator allocator;
    std::shared_ptr<StepJobs> jobs;
    std::vector<Record> records;
    ContactFilter contacts;
    StartVelocities3D velocities;
    ContactRecorder3D recorder;
    Joints joints{system, contacts};
    Queries3D queries{system, layers};
    SoftBodies3D softBodies{system, layers, allocator};

    // The characters of the world, which block each other, and the virtual characters that save their state.
    JPH::CharacterVsCharacterCollisionSimple characters;
    std::vector<VirtualCharacter3D*> virtualCharacters;

    // The ids of the bodies, which the hash of the layout and the list of the bodies reuse.
    mutable JPH::BodyIDVector layoutBodies;
    int collisionSteps = 1;
    float subStep = 0.0F;
    int stepThreads = 0;
    float stepMilliseconds = 0.0F;
};

} // namespace haylen::physics3d::jolt
