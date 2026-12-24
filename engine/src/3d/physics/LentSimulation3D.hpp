#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/Simulation3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Mat4.hpp"

namespace haylen::physics3d {

class ContractContactFilter3D;

// The simulation of a backend of the engine lent through `haylen.physics3d.Simulation3D`, such as a simulation of the built-in backend that a backend of a plugin wraps, which keeps the simulation until the receiver releases it. It takes the shapes that the backend lent, and the lists it writes come from storage that later calls reuse, so a call allocates nothing once its lists fit, while each thread of a batch of queries keeps storage of its own. A failure of the simulation that `std::invalid_argument` reports answers `invalid`.
class LentSimulation3D final : public Simulation3DProvider {
  public:
    // Lends the simulation and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static Simulation3DClient lend(std::unique_ptr<Simulation3D> simulation);

    [[nodiscard]] Simulation3DClient::StepReport step(float deltaSeconds) noexcept override;
    void readEvents(HaylenSink events) noexcept override;
    void setContactFilter(ContactFilter3DClient filter) noexcept override;
    void configure(const Simulation3DClient::Settings& options) override;
    [[nodiscard]] Simulation3DClient::Stats getStats() noexcept override;
    void drawDebug(haylen::debug::DebugDrawClient target) noexcept override;
    void shiftOrigin(haylen::math::Vec3 offset) noexcept override;
    [[nodiscard]] std::uint64_t computeStateHash() noexcept override;
    void saveState(HaylenSink bytes) noexcept override;
    [[nodiscard]] bool restoreState(std::span<const std::byte> state) noexcept override;
    [[nodiscard]] std::uint64_t computeLayoutHash() noexcept override;
    [[nodiscard]] HaylenHandle addBody(const Simulation3DClient::BodyOptions& options) override;
    void destroyBody(HaylenHandle body) noexcept override;
    [[nodiscard]] bool isBodyValid(HaylenHandle body) noexcept override;
    [[nodiscard]] Simulation3DClient::BodyOwner getBodyOwner(HaylenHandle body) noexcept override;
    void setBodyOwner(HaylenHandle body, Simulation3DClient::BodyOwner value) noexcept override;
    [[nodiscard]] std::uint64_t getBodySlot(HaylenHandle body) noexcept override;
    [[nodiscard]] Simulation3DClient::BodyType getBodyType(HaylenHandle body) noexcept override;
    void setBodyType(HaylenHandle body, Simulation3DClient::BodyType value) noexcept override;
    [[nodiscard]] Simulation3DClient::MotionQuality getMotionQuality(HaylenHandle body) noexcept override;
    void setMotionQuality(HaylenHandle body, Simulation3DClient::MotionQuality value) noexcept override;
    [[nodiscard]] Simulation3DClient::MotionLocks getMotionLocks(HaylenHandle body) noexcept override;
    void setMotionLocks(HaylenHandle body, const Simulation3DClient::MotionLocks& value) override;
    [[nodiscard]] BodyTransform3D getBodyTransform(HaylenHandle body) noexcept override;
    void setBodyTransform(HaylenHandle body, const BodyTransform3D& value) override;
    void moveBody(HaylenHandle body, const BodyTransform3D& target, float seconds) override;
    void readBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) noexcept override;
    void writeBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) noexcept override;
    [[nodiscard]] haylen::math::Vec3 getBodyVector(HaylenHandle body, Simulation3DClient::BodyVector which) noexcept override;
    void setBodyVector(HaylenHandle body, Simulation3DClient::BodyVector which, haylen::math::Vec3 value) noexcept override;
    [[nodiscard]] float getBodyValue(HaylenHandle body, Simulation3DClient::BodyValue which) noexcept override;
    void setBodyValue(HaylenHandle body, Simulation3DClient::BodyValue which, float value) noexcept override;
    [[nodiscard]] bool hasBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) noexcept override;
    void enableBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) noexcept override;
    void disableBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) noexcept override;
    [[nodiscard]] Simulation3DClient::CombineRule getCombineRule(HaylenHandle body, Simulation3DClient::BodyMaterial which) noexcept override;
    void setCombineRule(HaylenHandle body, Simulation3DClient::BodyMaterial which, Simulation3DClient::CombineRule value) noexcept override;
    void resetMass(HaylenHandle body) noexcept override;
    [[nodiscard]] haylen::math::Vec3 getVelocityAt(HaylenHandle body, haylen::math::Vec3 point) noexcept override;
    [[nodiscard]] haylen::math::Mat3 getBodyInverseInertia(HaylenHandle body) noexcept override;
    void pushBody(HaylenHandle body, const Simulation3DClient::Push& push) override;
    [[nodiscard]] haylen::math::Box3D getBodyBounds(HaylenHandle body) noexcept override;
    [[nodiscard]] bool applyBuoyancy(HaylenHandle body, const Simulation3DClient::Water& water) override;
    [[nodiscard]] Simulation3DClient::Forces takeBodyForces(HaylenHandle body) noexcept override;
    void addIgnoredPair(HaylenHandle first, HaylenHandle second) noexcept override;
    void removeIgnoredPair(HaylenHandle first, HaylenHandle second) noexcept override;
    void readJointRows(HaylenHandle body, HaylenSink rows) noexcept override;
    void markJointSolved(HaylenHandle joint, const Simulation3DClient::Forces& load) override;
    [[nodiscard]] Simulation3DClient::Events getBodyEvents(HaylenHandle body) noexcept override;
    void setBodyEvents(HaylenHandle body, const Simulation3DClient::Events& value) override;
    [[nodiscard]] Simulation3DClient::Filter getBodyFilter(HaylenHandle body) noexcept override;
    void setBodyFilter(HaylenHandle body, const Simulation3DClient::Filter& value) override;
    [[nodiscard]] Shape3DClient getBodyShape(HaylenHandle body) override;
    void setBodyShape(HaylenHandle body, Shape3DClient shape, const Simulation3DClient::ShapeChange& change) override;
    [[nodiscard]] std::uint64_t getChildCount(HaylenHandle body) noexcept override;
    [[nodiscard]] std::uint64_t addChild(HaylenHandle body, const ShapeChild3D& child) override;
    void removeChild(HaylenHandle body, std::uint64_t index) noexcept override;
    void setChildTransform(HaylenHandle body, std::uint64_t index, const BodyTransform3D& transform) override;
    [[nodiscard]] HaylenHandle addJoint(const Simulation3DClient::JointOptions& options) override;
    void destroyJoint(HaylenHandle joint) noexcept override;
    [[nodiscard]] bool isJointValid(HaylenHandle joint) noexcept override;
    [[nodiscard]] Simulation3DClient::JointType getJointType(HaylenHandle joint) noexcept override;
    [[nodiscard]] Simulation3DClient::JointBodies getJointBodies(HaylenHandle joint) noexcept override;
    [[nodiscard]] bool isJointEnabled(HaylenHandle joint) noexcept override;
    void enableJoint(HaylenHandle joint) noexcept override;
    void disableJoint(HaylenHandle joint) noexcept override;
    [[nodiscard]] std::int32_t getJointPriority(HaylenHandle joint) noexcept override;
    void setJointPriority(HaylenHandle joint, std::int32_t value) noexcept override;
    [[nodiscard]] Simulation3DClient::Load getJointLoad(HaylenHandle joint) noexcept override;
    [[nodiscard]] float getJointValue(HaylenHandle joint, Simulation3DClient::JointValue which) noexcept override;
    void setJointValue(HaylenHandle joint, Simulation3DClient::JointValue which, float value) noexcept override;
    void setJointLimits(HaylenHandle joint, float lower, float upper) noexcept override;
    [[nodiscard]] Simulation3DClient::Spring getLimitSpring(HaylenHandle joint) noexcept override;
    void setLimitSpring(HaylenHandle joint, const Simulation3DClient::Spring& value) override;
    [[nodiscard]] Simulation3DClient::Motor getJointMotor(HaylenHandle joint, Simulation3DClient::MotorSlot slot) noexcept override;
    void setJointMotor(HaylenHandle joint, Simulation3DClient::MotorSlot slot, const Simulation3DClient::Motor& value) override;
    [[nodiscard]] haylen::math::Quat getTargetRotation(HaylenHandle joint) noexcept override;
    void setTargetRotation(HaylenHandle joint, haylen::math::Quat value) noexcept override;
    [[nodiscard]] haylen::math::Vec3 getTargetAngularVelocity(HaylenHandle joint) noexcept override;
    void setTargetAngularVelocity(HaylenHandle joint, haylen::math::Vec3 value) noexcept override;
    [[nodiscard]] Simulation3DClient::AxisSettings getJointAxis(HaylenHandle joint, Simulation3DClient::JointAxis axis) noexcept override;
    void setJointAxis(HaylenHandle joint, Simulation3DClient::JointAxis axis, const Simulation3DClient::AxisSettings& value) override;
    [[nodiscard]] CharacterMotion3DClient createCharacter(const CharacterMotion3DClient::Options& options) override;
    [[nodiscard]] RigidCharacterMotion3DClient createRigidCharacter(const RigidCharacterMotion3DClient::Options& options) override;
    [[nodiscard]] WheeledVehicleMotion3DClient createWheeledVehicle(HaylenHandle chassis, const WheeledVehicleMotion3DClient::Options& options) override;
    [[nodiscard]] TrackedVehicleMotion3DClient createTrackedVehicle(HaylenHandle chassis, const TrackedVehicleMotion3DClient::Options& options) override;
    [[nodiscard]] HaylenHandle addSoftBody(const Simulation3DClient::SoftBodyOptions& options) override;
    void destroySoftBody(HaylenHandle softBody) noexcept override;
    [[nodiscard]] bool isSoftBodyValid(HaylenHandle softBody) noexcept override;
    [[nodiscard]] haylen::math::Box3D getSoftBodyBounds(HaylenHandle softBody) noexcept override;
    [[nodiscard]] bool isSoftBodyAwake(HaylenHandle softBody) noexcept override;
    void wakeSoftBody(HaylenHandle softBody) noexcept override;
    void sleepSoftBody(HaylenHandle softBody) noexcept override;
    [[nodiscard]] std::int32_t getSoftBodyIterations(HaylenHandle softBody) noexcept override;
    void setSoftBodyIterations(HaylenHandle softBody, std::int32_t value) noexcept override;
    [[nodiscard]] float getSoftBodyValue(HaylenHandle softBody, Simulation3DClient::SoftBodyValue which) noexcept override;
    void setSoftBodyValue(HaylenHandle softBody, Simulation3DClient::SoftBodyValue which, float value) noexcept override;
    [[nodiscard]] Simulation3DClient::Filter getSoftBodyFilter(HaylenHandle softBody) noexcept override;
    void setSoftBodyFilter(HaylenHandle softBody, const Simulation3DClient::Filter& value) override;
    void readSoftBodyVertices(HaylenHandle softBody, Simulation3DClient::VertexData which, varn_dataview* values) noexcept override;
    void writeSoftBodyVelocities(HaylenHandle softBody, varn_dataview* values) noexcept override;
    [[nodiscard]] bool isSoftBodyVertexPinned(HaylenHandle softBody, std::uint32_t vertex) noexcept override;
    void pinSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex) noexcept override;
    void unpinSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex) noexcept override;
    void moveSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex, haylen::math::Vec3 target, float seconds) noexcept override;
    void blowSoftBody(HaylenHandle softBody, const Simulation3DClient::Air& air) override;
    void skinSoftBody(HaylenHandle softBody, const Simulation3DClient::Skin& skin) override;
    void collectSoftBodies(haylen::math::Box3D box, std::uint32_t mask, HaylenSink softBodies) noexcept override;
    void collectActiveBodies(HaylenSink bodies) noexcept override;
    void collectBodies(HaylenSink bodies) noexcept override;
    void collectJoints(HaylenSink joints) noexcept override;
    [[nodiscard]] haylen::math::Box3D getBounds() noexcept override;
    [[nodiscard]] Simulation3DClient::Hit castRay(const Simulation3DClient::Ray& ray, Simulation3DClient::Collect collect, const Simulation3DClient::QueryFilter& filter) override;
    void castRayAll(const Simulation3DClient::Ray& ray, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) override;
    [[nodiscard]] Simulation3DClient::Hit castShape(const Simulation3DClient::ShapeCast& cast, Simulation3DClient::Collect collect, const Simulation3DClient::QueryFilter& filter) override;
    void castShapeAll(const Simulation3DClient::ShapeCast& cast, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) override;
    void collideShape(const Simulation3DClient::PlacedShape& placed, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) override;
    void collideContacts(const Simulation3DClient::PlacedShape& placed, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) override;
    void collidePoint(haylen::math::Vec3 point, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override;
    void collideSphere(const Simulation3DClient::Sphere& sphere, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override;
    void overlapBounds(haylen::math::Box3D box, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override;
    void release() noexcept override;

  private:
    explicit LentSimulation3D(std::unique_ptr<Simulation3D> lent) noexcept;

    static void writeHits(HaylenSink sink, std::vector<Simulation3D::Hit>& found);
    static void writeBodies(HaylenSink sink, std::vector<Simulation3D::BodyId>& found);
    [[nodiscard]] static std::span<float> floatsOf(varn_dataview* view) noexcept;

    std::unique_ptr<Simulation3D> simulation;
    std::unique_ptr<ContractContactFilter3D> contactFilter;
    std::vector<std::byte> saved;
    std::vector<Simulation3D::JointRow> rows;
    std::vector<Simulation3D::BodyId> bodyIds;
    std::vector<Simulation3D::JointId> jointIds;
    std::vector<Simulation3D::SoftBodyId> softBodyIds;
    std::vector<math::Mat4> matrices;
};

} // namespace haylen::physics3d
