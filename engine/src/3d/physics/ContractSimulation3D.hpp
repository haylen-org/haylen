#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <varn/dataview/DataView.h>

#include "3d/physics/ContractTypes3D.hpp"
#include "haylen/3d/physics/PhysicsCapabilities3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::physics3d {

class LentContactFilter3D;

// The simulation of a world that a backend of a plugin makes through `haylen.physics3d.Simulation3D`, which releases the simulation as it ends. It keeps the shape of every body and soft body, the shapes that the bodies of its characters took among them, since the plugin borrows each shape while a body has it, and the children of the own copy of each mutable compound, which make the shape that the copy of the plugin reports. The events of a step are read once after it, so the world reads them without a call. A call that needs a capability which the backend does not name fails with `unsupported`, while a value that every body has without the capability, such as locks that hold no axis, needs none. A failure of the plugin that `invalid` names throws `std::invalid_argument`, as a backend of the engine does.
class ContractSimulation3D final : public Simulation3D {
  public:
    // The backend is known by its name, and `described` is how a sentence names it, such as `3D physics backend "acme"`.
    ContractSimulation3D(Simulation3DClient simulation, std::string_view backend, const PhysicsCapabilities3D& named, std::string_view described);
    ~ContractSimulation3D() override;

    ContractSimulation3D(const ContractSimulation3D&) = delete;
    ContractSimulation3D& operator=(const ContractSimulation3D&) = delete;

    // Keeps the shape of a body that a motion of a character made, or forgets it once the body is gone.
    void trackBody(BodyId id, const std::shared_ptr<const CollisionShape3D>& shape);
    void forgetBody(BodyId id) noexcept;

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
    [[nodiscard]] Body3D::Events getBodyEvents(BodyId id) const override;
    void setBodyEvents(BodyId id, const Body3D::Events& value) override;
    [[nodiscard]] CollisionFilter3D getBodyFilter(BodyId id) const override;
    void setBodyFilter(BodyId id, const CollisionFilter3D& value) override;
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> getBodyShape(BodyId id) const override;
    void setBodyShape(BodyId id, const std::shared_ptr<const CollisionShape3D>& value, const std::optional<math::Box3D>& changed) override;
    [[nodiscard]] std::size_t getChildCount(BodyId id) const override;
    std::size_t addChild(BodyId id, const CollisionShape3D::Child& child) override;
    void removeChild(BodyId id, std::size_t index) override;
    void setChildTransform(BodyId id, std::size_t index, const Body3D::Transform& value) override;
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
    [[nodiscard]] std::unique_ptr<CharacterMotion3D> createCharacter(const Character3D::Options& options) override;
    [[nodiscard]] std::unique_ptr<RigidCharacterMotion3D> createRigidCharacter(const RigidCharacter3D::Options& options) override;
    [[nodiscard]] std::unique_ptr<WheeledVehicleMotion3D> createWheeledVehicle(BodyId chassis, const WheeledVehicle3D::Options& options) override;
    [[nodiscard]] std::unique_ptr<TrackedVehicleMotion3D> createTrackedVehicle(BodyId chassis, const TrackedVehicle3D::Options& options) override;
    [[nodiscard]] std::optional<SoftBodyId> addSoftBody(const SoftBody3D::Options& options) override;
    void destroySoftBody(SoftBodyId id) override;
    [[nodiscard]] bool isSoftBodyValid(SoftBodyId id) const noexcept override;
    [[nodiscard]] std::shared_ptr<const SoftBodyShape3D> getSoftBodyShape(SoftBodyId id) const override;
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
    [[nodiscard]] math::Box3D getBounds() const override;
    [[nodiscard]] std::optional<Hit> castRay(const math::Ray3D& ray, Collect collect, const QueryFilter& filter) const override;
    void castRayAll(const math::Ray3D& ray, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    [[nodiscard]] std::optional<Hit> castShape(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, Collect collect, const QueryFilter& filter) const override;
    void castShapeAll(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    void collideShape(const CollisionShape3D& shape, const Body3D::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    void collideContacts(const CollisionShape3D& shape, const Body3D::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    void queryPoint(math::Vec3 point, const QueryFilter& filter, std::vector<BodyId>& found) const override;
    void querySphere(const math::Sphere3D& sphere, const QueryFilter& filter, std::vector<BodyId>& found) const override;
    void queryBox(const math::Box3D& box, const QueryFilter& filter, std::vector<BodyId>& found) const override;

  private:
    // The shape that a body took, with the children of its own copy of a mutable compound and the shape that reports that copy, which a change of the children drops.
    struct BodyShape {
        std::shared_ptr<const CollisionShape3D> shape;
        std::vector<CollisionShape3D::Child> children;
        mutable std::shared_ptr<const CollisionShape3D> copy;
    };

    void require(bool named, std::string_view lacks) const;

    // Grows the floats that a view lends the plugin to hold the count, so the views of later calls allocate nothing once they fit.
    [[nodiscard]] varn_dataview* lendFloats(std::size_t count) const;
    void readEvents();

    Simulation3DClient client;
    std::string backendName;
    std::string backendDescribed;
    PhysicsCapabilities3D capabilities;
    std::unordered_map<BodyId, BodyShape> bodies;
    std::unordered_map<SoftBodyId, std::shared_ptr<const SoftBodyShape3D>> softBodies;
    std::vector<Event> events;
    std::unique_ptr<LentContactFilter3D> contactFilter;
    ContractTypes3D::JointLists jointLists;
    std::vector<HaylenMat4> skin;
    mutable std::vector<float> floats;
    mutable varn::dataview::DataView floatsView;
};

} // namespace haylen::physics3d
