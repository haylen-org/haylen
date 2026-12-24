#include "3d/physics/LentSimulation3D.hpp"

#include <optional>
#include <utility>

#include <varn/dataview/DataView.h>

#include "3d/physics/ContractContactFilter3D.hpp"
#include "3d/physics/ContractTypes3D.hpp"
#include "3d/physics/LentCharacterMotion3D.hpp"
#include "3d/physics/LentRigidCharacterMotion3D.hpp"
#include "3d/physics/LentShape3D.hpp"
#include "3d/physics/LentSoftBodyShape3D.hpp"
#include "3d/physics/LentTrackedVehicleMotion3D.hpp"
#include "3d/physics/LentWheeledVehicleMotion3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/SinkList.hpp"

namespace haylen::physics3d {

LentSimulation3D::LentSimulation3D(std::unique_ptr<Simulation3D> lent) noexcept : Simulation3DProvider(this), simulation(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
Simulation3DClient LentSimulation3D::lend(std::unique_ptr<Simulation3D> simulation) {
    auto* lent = new LentSimulation3D(std::move(simulation));
    return lent->getClient();
}

Simulation3DClient::StepReport LentSimulation3D::step(float deltaSeconds) noexcept {
    return ContractTypes3D::toContract(simulation->step(deltaSeconds));
}

// The points of each event cross from storage on the stack.
void LentSimulation3D::readEvents(HaylenSink events) noexcept {
    for (const Simulation3D::Event& event : simulation->getEvents()) {
        ContractTypes3D::ContactPoints points{};
        ContractTypes3D::write(events, ContractTypes3D::toContract(event, points));
    }
}

// The simulation takes the new handler before the one it had ends.
void LentSimulation3D::setContactFilter(ContactFilter3DClient filter) noexcept {
    if (!filter.isPresent()) {
        simulation->setContactHandler(nullptr);
        contactFilter.reset();
        return;
    }

    auto handler = std::make_unique<ContractContactFilter3D>(filter);
    simulation->setContactHandler(handler.get());
    contactFilter = std::move(handler);
}

void LentSimulation3D::configure(const Simulation3DClient::Settings& options) {
    simulation->configure(ContractTypes3D::fromContract(options));
}

Simulation3DClient::Stats LentSimulation3D::getStats() noexcept {
    return ContractTypes3D::toContract(simulation->getStats());
}

void LentSimulation3D::drawDebug(haylen::debug::DebugDrawClient target) noexcept {
    simulation->drawDebug(target);
}

void LentSimulation3D::shiftOrigin(haylen::math::Vec3 offset) noexcept {
    simulation->shiftOrigin(offset);
}

std::uint64_t LentSimulation3D::computeStateHash() noexcept {
    return simulation->computeStateHash();
}

// The bytes of the simulation are kept between saves, so a world that saves often allocates nothing once they fit.
void LentSimulation3D::saveState(HaylenSink bytes) noexcept {
    saved.clear();
    simulation->saveState(saved);
    ContractTypes3D::writeBytes(bytes, saved);
}

bool LentSimulation3D::restoreState(std::span<const std::byte> state) noexcept {
    return simulation->restoreState(state);
}

std::uint64_t LentSimulation3D::computeLayoutHash() noexcept {
    return simulation->computeLayoutHash();
}

HaylenHandle LentSimulation3D::addBody(const Simulation3DClient::BodyOptions& options) {
    const Body3D::Options received = ContractTypes3D::fromContract(options);
    return core::ContractError::asInvalidResult([this, &received] { return simulation->addBody(received); }).value_or(0);
}

void LentSimulation3D::destroyBody(HaylenHandle body) noexcept {
    simulation->destroyBody(body);
}

bool LentSimulation3D::isBodyValid(HaylenHandle body) noexcept {
    return simulation->isBodyValid(body);
}

Simulation3DClient::BodyOwner LentSimulation3D::getBodyOwner(HaylenHandle body) noexcept {
    return ContractTypes3D::toEnum<Simulation3DClient::BodyOwner>(simulation->getBodyOwner(body));
}

void LentSimulation3D::setBodyOwner(HaylenHandle body, Simulation3DClient::BodyOwner value) noexcept {
    simulation->setBodyOwner(body, ContractTypes3D::toEnum<Simulation3D::BodyOwner>(value));
}

std::uint64_t LentSimulation3D::getBodySlot(HaylenHandle body) noexcept {
    return simulation->getBodySlot(body);
}

Simulation3DClient::BodyType LentSimulation3D::getBodyType(HaylenHandle body) noexcept {
    return ContractTypes3D::toEnum<Simulation3DClient::BodyType>(simulation->getBodyType(body));
}

void LentSimulation3D::setBodyType(HaylenHandle body, Simulation3DClient::BodyType value) noexcept {
    simulation->setBodyType(body, ContractTypes3D::toEnum<Body3D::Type>(value));
}

Simulation3DClient::MotionQuality LentSimulation3D::getMotionQuality(HaylenHandle body) noexcept {
    return ContractTypes3D::toEnum<Simulation3DClient::MotionQuality>(simulation->getMotionQuality(body));
}

void LentSimulation3D::setMotionQuality(HaylenHandle body, Simulation3DClient::MotionQuality value) noexcept {
    simulation->setMotionQuality(body, ContractTypes3D::toEnum<Body3D::MotionQuality>(value));
}

Simulation3DClient::MotionLocks LentSimulation3D::getMotionLocks(HaylenHandle body) noexcept {
    return ContractTypes3D::toContract(simulation->getMotionLocks(body));
}

void LentSimulation3D::setMotionLocks(HaylenHandle body, const Simulation3DClient::MotionLocks& value) {
    simulation->setMotionLocks(body, ContractTypes3D::fromContract(value));
}

BodyTransform3D LentSimulation3D::getBodyTransform(HaylenHandle body) noexcept {
    return ContractTypes3D::toContract(simulation->getBodyTransform(body));
}

void LentSimulation3D::setBodyTransform(HaylenHandle body, const BodyTransform3D& value) {
    simulation->setBodyTransform(body, ContractTypes3D::fromContract(value));
}

void LentSimulation3D::moveBody(HaylenHandle body, const BodyTransform3D& target, float seconds) {
    simulation->moveBody(body, ContractTypes3D::fromContract(target), seconds);
}

void LentSimulation3D::readBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) noexcept {
    simulation->readBodyTransforms(bodies, floatsOf(values));
}

void LentSimulation3D::writeBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) noexcept {
    simulation->writeBodyTransforms(bodies, floatsOf(values));
}

haylen::math::Vec3 LentSimulation3D::getBodyVector(HaylenHandle body, Simulation3DClient::BodyVector which) noexcept {
    return simulation->getBodyVector(body, ContractTypes3D::toEnum<Body3D::Vector>(which));
}

void LentSimulation3D::setBodyVector(HaylenHandle body, Simulation3DClient::BodyVector which, haylen::math::Vec3 value) noexcept {
    simulation->setBodyVector(body, ContractTypes3D::toEnum<Body3D::Vector>(which), value);
}

float LentSimulation3D::getBodyValue(HaylenHandle body, Simulation3DClient::BodyValue which) noexcept {
    return simulation->getBodyValue(body, ContractTypes3D::toEnum<Body3D::Value>(which));
}

void LentSimulation3D::setBodyValue(HaylenHandle body, Simulation3DClient::BodyValue which, float value) noexcept {
    simulation->setBodyValue(body, ContractTypes3D::toEnum<Body3D::Value>(which), value);
}

bool LentSimulation3D::hasBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) noexcept {
    return simulation->hasBodyFlag(body, ContractTypes3D::toEnum<Body3D::Flag>(which));
}

void LentSimulation3D::enableBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) noexcept {
    simulation->setBodyFlag(body, ContractTypes3D::toEnum<Body3D::Flag>(which), true);
}

void LentSimulation3D::disableBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) noexcept {
    simulation->setBodyFlag(body, ContractTypes3D::toEnum<Body3D::Flag>(which), false);
}

Simulation3DClient::CombineRule LentSimulation3D::getCombineRule(HaylenHandle body, Simulation3DClient::BodyMaterial which) noexcept {
    return ContractTypes3D::toEnum<Simulation3DClient::CombineRule>(simulation->getCombineRule(body, ContractTypes3D::toEnum<Body3D::Material>(which)));
}

void LentSimulation3D::setCombineRule(HaylenHandle body, Simulation3DClient::BodyMaterial which, Simulation3DClient::CombineRule value) noexcept {
    simulation->setCombineRule(body, ContractTypes3D::toEnum<Body3D::Material>(which), ContractTypes3D::toEnum<Body3D::CombineRule>(value));
}

void LentSimulation3D::resetMass(HaylenHandle body) noexcept {
    simulation->resetMass(body);
}

haylen::math::Vec3 LentSimulation3D::getVelocityAt(HaylenHandle body, haylen::math::Vec3 point) noexcept {
    return simulation->getVelocityAt(body, point);
}

haylen::math::Mat3 LentSimulation3D::getBodyInverseInertia(HaylenHandle body) noexcept {
    return simulation->getBodyInverseInertia(body);
}

void LentSimulation3D::pushBody(HaylenHandle body, const Simulation3DClient::Push& push) {
    const std::optional<math::Vec3> point = push.hasPoint ? std::optional<math::Vec3>(push.point) : std::nullopt;
    simulation->pushBody(body, ContractTypes3D::toEnum<Body3D::Push>(push.kind), push.value, point, push.wake);
}

haylen::math::Box3D LentSimulation3D::getBodyBounds(HaylenHandle body) noexcept {
    return simulation->getBodyBounds(body);
}

bool LentSimulation3D::applyBuoyancy(HaylenHandle body, const Simulation3DClient::Water& water) {
    const Body3D::Water received{.surface = water.surface, .normal = water.normal, .buoyancy = water.buoyancy, .linearDrag = water.linearDrag, .angularDrag = water.angularDrag, .flow = water.flow};
    return simulation->applyBuoyancy(body, received, water.gravity, water.deltaSeconds, water.wake);
}

Simulation3DClient::Forces LentSimulation3D::takeBodyForces(HaylenHandle body) noexcept {
    return ContractTypes3D::toContract(simulation->takeBodyForces(body));
}

void LentSimulation3D::addIgnoredPair(HaylenHandle first, HaylenHandle second) noexcept {
    simulation->addIgnoredPair(first, second);
}

void LentSimulation3D::removeIgnoredPair(HaylenHandle first, HaylenHandle second) noexcept {
    simulation->removeIgnoredPair(first, second);
}

void LentSimulation3D::readJointRows(HaylenHandle body, HaylenSink sink) noexcept {
    simulation->readJointRows(body, rows);
    core::SinkList::write(rows, [sink](const Simulation3D::JointRow& row) { ContractTypes3D::write(sink, ContractTypes3D::toContract(row)); });
}

void LentSimulation3D::markJointSolved(HaylenHandle joint, const Simulation3DClient::Forces& load) {
    simulation->markJointSolved(joint, ContractTypes3D::fromContract(load));
}

Simulation3DClient::Events LentSimulation3D::getBodyEvents(HaylenHandle body) noexcept {
    return ContractTypes3D::toContract(simulation->getBodyEvents(body));
}

void LentSimulation3D::setBodyEvents(HaylenHandle body, const Simulation3DClient::Events& value) {
    simulation->setBodyEvents(body, ContractTypes3D::fromContract(value));
}

Simulation3DClient::Filter LentSimulation3D::getBodyFilter(HaylenHandle body) noexcept {
    return ContractTypes3D::toContract(simulation->getBodyFilter(body));
}

void LentSimulation3D::setBodyFilter(HaylenHandle body, const Simulation3DClient::Filter& value) {
    simulation->setBodyFilter(body, ContractTypes3D::fromContract(value));
}

// Each call lends the shape again, which the caller releases.
Shape3DClient LentSimulation3D::getBodyShape(HaylenHandle body) {
    return LentShape3D::lend(simulation->getBodyShape(body));
}

void LentSimulation3D::setBodyShape(HaylenHandle body, Shape3DClient shape, const Simulation3DClient::ShapeChange& change) {
    simulation->setBodyShape(body, LentShape3D::find(shape), change.hasBox ? std::optional(change.box) : std::nullopt);
}

std::uint64_t LentSimulation3D::getChildCount(HaylenHandle body) noexcept {
    return simulation->getChildCount(body);
}

std::uint64_t LentSimulation3D::addChild(HaylenHandle body, const ShapeChild3D& child) {
    return simulation->addChild(body, {.shape = LentShape3D::find(child.shape), .position = child.position, .rotation = child.rotation});
}

void LentSimulation3D::removeChild(HaylenHandle body, std::uint64_t index) noexcept {
    simulation->removeChild(body, static_cast<std::size_t>(index));
}

void LentSimulation3D::setChildTransform(HaylenHandle body, std::uint64_t index, const BodyTransform3D& value) {
    simulation->setChildTransform(body, static_cast<std::size_t>(index), ContractTypes3D::fromContract(value));
}

HaylenHandle LentSimulation3D::addJoint(const Simulation3DClient::JointOptions& options) {
    const Joint3D::Options received = core::ContractError::asInvalidResult([&options] { return ContractTypes3D::fromContract(options); });
    const std::optional<Simulation3D::BodyId> second = options.second == 0 ? std::nullopt : std::optional<Simulation3D::BodyId>(options.second);
    return core::ContractError::asInvalidResult([this, &options, second, &received] { return simulation->addJoint(ContractTypes3D::toEnum<Joint3D::Type>(options.type), options.first, second, received); });
}

void LentSimulation3D::destroyJoint(HaylenHandle joint) noexcept {
    simulation->destroyJoint(joint);
}

bool LentSimulation3D::isJointValid(HaylenHandle joint) noexcept {
    return simulation->isJointValid(joint);
}

Simulation3DClient::JointType LentSimulation3D::getJointType(HaylenHandle joint) noexcept {
    return ContractTypes3D::toEnum<Simulation3DClient::JointType>(simulation->getJointType(joint));
}

Simulation3DClient::JointBodies LentSimulation3D::getJointBodies(HaylenHandle joint) noexcept {
    const auto [first, second] = simulation->getJointBodies(joint);
    return {.first = first, .second = second.value_or(0)};
}

bool LentSimulation3D::isJointEnabled(HaylenHandle joint) noexcept {
    return simulation->isJointEnabled(joint);
}

void LentSimulation3D::enableJoint(HaylenHandle joint) noexcept {
    simulation->setJointEnabled(joint, true);
}

void LentSimulation3D::disableJoint(HaylenHandle joint) noexcept {
    simulation->setJointEnabled(joint, false);
}

std::int32_t LentSimulation3D::getJointPriority(HaylenHandle joint) noexcept {
    return simulation->getJointPriority(joint);
}

void LentSimulation3D::setJointPriority(HaylenHandle joint, std::int32_t value) noexcept {
    simulation->setJointPriority(joint, value);
}

Simulation3DClient::Load LentSimulation3D::getJointLoad(HaylenHandle joint) noexcept {
    return ContractTypes3D::toContract(simulation->getJointLoad(joint));
}

float LentSimulation3D::getJointValue(HaylenHandle joint, Simulation3DClient::JointValue which) noexcept {
    return simulation->getJointValue(joint, ContractTypes3D::toEnum<Joint3D::Value>(which));
}

void LentSimulation3D::setJointValue(HaylenHandle joint, Simulation3DClient::JointValue which, float value) noexcept {
    simulation->setJointValue(joint, ContractTypes3D::toEnum<Joint3D::Value>(which), value);
}

void LentSimulation3D::setJointLimits(HaylenHandle joint, float lower, float upper) noexcept {
    simulation->setJointLimits(joint, lower, upper);
}

Simulation3DClient::Spring LentSimulation3D::getLimitSpring(HaylenHandle joint) noexcept {
    return ContractTypes3D::toContract(simulation->getLimitSpring(joint));
}

void LentSimulation3D::setLimitSpring(HaylenHandle joint, const Simulation3DClient::Spring& value) {
    simulation->setLimitSpring(joint, ContractTypes3D::fromContract(value));
}

Simulation3DClient::Motor LentSimulation3D::getJointMotor(HaylenHandle joint, Simulation3DClient::MotorSlot slot) noexcept {
    return ContractTypes3D::toContract(simulation->getJointMotor(joint, ContractTypes3D::toEnum<Joint3D::MotorSlot>(slot)));
}

void LentSimulation3D::setJointMotor(HaylenHandle joint, Simulation3DClient::MotorSlot slot, const Simulation3DClient::Motor& value) {
    simulation->setJointMotor(joint, ContractTypes3D::toEnum<Joint3D::MotorSlot>(slot), ContractTypes3D::fromContract(value));
}

haylen::math::Quat LentSimulation3D::getTargetRotation(HaylenHandle joint) noexcept {
    return simulation->getTargetRotation(joint);
}

void LentSimulation3D::setTargetRotation(HaylenHandle joint, haylen::math::Quat value) noexcept {
    simulation->setTargetRotation(joint, value);
}

haylen::math::Vec3 LentSimulation3D::getTargetAngularVelocity(HaylenHandle joint) noexcept {
    return simulation->getTargetAngularVelocity(joint);
}

void LentSimulation3D::setTargetAngularVelocity(HaylenHandle joint, haylen::math::Vec3 value) noexcept {
    simulation->setTargetAngularVelocity(joint, value);
}

Simulation3DClient::AxisSettings LentSimulation3D::getJointAxis(HaylenHandle joint, Simulation3DClient::JointAxis axis) noexcept {
    return ContractTypes3D::toContract(simulation->getJointAxis(joint, ContractTypes3D::toEnum<Joint3D::Axis>(axis)));
}

void LentSimulation3D::setJointAxis(HaylenHandle joint, Simulation3DClient::JointAxis axis, const Simulation3DClient::AxisSettings& value) {
    simulation->setJointAxis(joint, ContractTypes3D::toEnum<Joint3D::Axis>(axis), ContractTypes3D::fromContract(value));
}

CharacterMotion3DClient LentSimulation3D::createCharacter(const CharacterMotion3DClient::Options& options) {
    const Character3D::Options received = ContractTypes3D::fromContract(options);
    return LentCharacterMotion3D::lend(core::ContractError::asInvalidResult([this, &received] { return simulation->createCharacter(received); }));
}

RigidCharacterMotion3DClient LentSimulation3D::createRigidCharacter(const RigidCharacterMotion3DClient::Options& options) {
    const RigidCharacter3D::Options received = ContractTypes3D::fromContract(options);
    return LentRigidCharacterMotion3D::lend(core::ContractError::asInvalidResult([this, &received] { return simulation->createRigidCharacter(received); }));
}

WheeledVehicleMotion3DClient LentSimulation3D::createWheeledVehicle(HaylenHandle chassis, const WheeledVehicleMotion3DClient::Options& options) {
    const WheeledVehicle3D::Options received = ContractTypes3D::fromContract(options);
    return LentWheeledVehicleMotion3D::lend(core::ContractError::asInvalidResult([this, chassis, &received] { return simulation->createWheeledVehicle(chassis, received); }));
}

TrackedVehicleMotion3DClient LentSimulation3D::createTrackedVehicle(HaylenHandle chassis, const TrackedVehicleMotion3DClient::Options& options) {
    const TrackedVehicle3D::Options received = ContractTypes3D::fromContract(options);
    return LentTrackedVehicleMotion3D::lend(core::ContractError::asInvalidResult([this, chassis, &received] { return simulation->createTrackedVehicle(chassis, received); }));
}

HaylenHandle LentSimulation3D::addSoftBody(const Simulation3DClient::SoftBodyOptions& options) {
    const SoftBody3D::Options received = ContractTypes3D::fromContract(options);
    return core::ContractError::asInvalidResult([this, &received] { return simulation->addSoftBody(received); }).value_or(0);
}

void LentSimulation3D::destroySoftBody(HaylenHandle softBody) noexcept {
    simulation->destroySoftBody(softBody);
}

bool LentSimulation3D::isSoftBodyValid(HaylenHandle softBody) noexcept {
    return simulation->isSoftBodyValid(softBody);
}

haylen::math::Box3D LentSimulation3D::getSoftBodyBounds(HaylenHandle softBody) noexcept {
    return simulation->getSoftBodyBounds(softBody);
}

bool LentSimulation3D::isSoftBodyAwake(HaylenHandle softBody) noexcept {
    return simulation->isSoftBodyAwake(softBody);
}

void LentSimulation3D::wakeSoftBody(HaylenHandle softBody) noexcept {
    simulation->setSoftBodyAwake(softBody, true);
}

void LentSimulation3D::sleepSoftBody(HaylenHandle softBody) noexcept {
    simulation->setSoftBodyAwake(softBody, false);
}

std::int32_t LentSimulation3D::getSoftBodyIterations(HaylenHandle softBody) noexcept {
    return simulation->getSoftBodyIterations(softBody);
}

void LentSimulation3D::setSoftBodyIterations(HaylenHandle softBody, std::int32_t value) noexcept {
    simulation->setSoftBodyIterations(softBody, value);
}

float LentSimulation3D::getSoftBodyValue(HaylenHandle softBody, Simulation3DClient::SoftBodyValue which) noexcept {
    return simulation->getSoftBodyValue(softBody, ContractTypes3D::toEnum<SoftBody3D::Value>(which));
}

void LentSimulation3D::setSoftBodyValue(HaylenHandle softBody, Simulation3DClient::SoftBodyValue which, float value) noexcept {
    simulation->setSoftBodyValue(softBody, ContractTypes3D::toEnum<SoftBody3D::Value>(which), value);
}

Simulation3DClient::Filter LentSimulation3D::getSoftBodyFilter(HaylenHandle softBody) noexcept {
    return ContractTypes3D::toContract(simulation->getSoftBodyFilter(softBody));
}

void LentSimulation3D::setSoftBodyFilter(HaylenHandle softBody, const Simulation3DClient::Filter& value) {
    simulation->setSoftBodyFilter(softBody, ContractTypes3D::fromContract(value));
}

void LentSimulation3D::readSoftBodyVertices(HaylenHandle softBody, Simulation3DClient::VertexData which, varn_dataview* values) noexcept {
    simulation->readSoftBodyVertices(softBody, ContractTypes3D::toEnum<SoftBody3D::VertexData>(which), floatsOf(values));
}

void LentSimulation3D::writeSoftBodyVelocities(HaylenHandle softBody, varn_dataview* values) noexcept {
    simulation->writeSoftBodyVelocities(softBody, floatsOf(values));
}

bool LentSimulation3D::isSoftBodyVertexPinned(HaylenHandle softBody, std::uint32_t vertex) noexcept {
    return simulation->isSoftBodyVertexPinned(softBody, vertex);
}

void LentSimulation3D::pinSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex) noexcept {
    simulation->setSoftBodyVertexPinned(softBody, vertex, true);
}

void LentSimulation3D::unpinSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex) noexcept {
    simulation->setSoftBodyVertexPinned(softBody, vertex, false);
}

void LentSimulation3D::moveSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex, haylen::math::Vec3 target, float seconds) noexcept {
    simulation->moveSoftBodyVertex(softBody, vertex, target, seconds);
}

void LentSimulation3D::blowSoftBody(HaylenHandle softBody, const Simulation3DClient::Air& air) {
    simulation->blowSoftBody(softBody, air.velocity, air.drag, air.acceleration, air.deltaSeconds);
}

// The matrices are kept between skins, so a soft body that follows a skeleton allocates nothing once they fit.
void LentSimulation3D::skinSoftBody(HaylenHandle softBody, const Simulation3DClient::Skin& skin) {
    matrices.clear();
    for (const HaylenMat4& matrix : skin.matrices) {
        matrices.push_back(core::ContractValues::fromC(matrix));
    }

    simulation->skinSoftBody(softBody, matrices, skin.hard);
}

void LentSimulation3D::collectSoftBodies(haylen::math::Box3D box, std::uint32_t mask, HaylenSink softBodies) noexcept {
    simulation->collectSoftBodies(box, mask, softBodyIds);
    core::SinkList::write(softBodyIds, [softBodies](Simulation3D::SoftBodyId id) { ContractTypes3D::write(softBodies, Simulation3DClient::SoftBodyEntry{.softBody = id}); });
}

void LentSimulation3D::collectActiveBodies(HaylenSink bodies) noexcept {
    simulation->collectActiveBodies(bodyIds);
    writeBodies(bodies, bodyIds);
}

void LentSimulation3D::collectBodies(HaylenSink bodies) noexcept {
    simulation->collectBodies(bodyIds);
    writeBodies(bodies, bodyIds);
}

void LentSimulation3D::collectJoints(HaylenSink joints) noexcept {
    simulation->collectJoints(jointIds);
    core::SinkList::write(jointIds, [joints](Simulation3D::JointId id) { ContractTypes3D::write(joints, Simulation3DClient::JointEntry{.joint = id}); });
}

haylen::math::Box3D LentSimulation3D::getBounds() noexcept {
    return simulation->getBounds();
}

Simulation3DClient::Hit LentSimulation3D::castRay(const Simulation3DClient::Ray& ray, Simulation3DClient::Collect collect, const Simulation3DClient::QueryFilter& filter) {
    const std::optional<Simulation3D::Hit> hit = simulation->castRay(ContractTypes3D::fromContract(ray), ContractTypes3D::toEnum<Simulation3D::Collect>(collect), ContractTypes3D::fromContract(filter));
    return hit ? ContractTypes3D::toContract(*hit) : Simulation3DClient::Hit{};
}

// The threads of a batch of queries run side by side, so each thread keeps the hits of its queries, which its next query reuses.
void LentSimulation3D::castRayAll(const Simulation3DClient::Ray& ray, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) {
    thread_local std::vector<Simulation3D::Hit> found;
    simulation->castRayAll(ContractTypes3D::fromContract(ray), ContractTypes3D::fromContract(filter), found);
    writeHits(hits, found);
}

Simulation3DClient::Hit LentSimulation3D::castShape(const Simulation3DClient::ShapeCast& cast, Simulation3DClient::Collect collect, const Simulation3DClient::QueryFilter& filter) {
    const std::shared_ptr<const CollisionShape3D> shape = LentShape3D::find(cast.shape);
    const std::optional<Simulation3D::Hit> hit = simulation->castShape(*shape, ContractTypes3D::fromContract(cast.start), cast.motion, ContractTypes3D::toEnum<Simulation3D::Collect>(collect), ContractTypes3D::fromContract(filter));
    return hit ? ContractTypes3D::toContract(*hit) : Simulation3DClient::Hit{};
}

void LentSimulation3D::castShapeAll(const Simulation3DClient::ShapeCast& cast, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) {
    thread_local std::vector<Simulation3D::Hit> found;
    const std::shared_ptr<const CollisionShape3D> shape = LentShape3D::find(cast.shape);
    simulation->castShapeAll(*shape, ContractTypes3D::fromContract(cast.start), cast.motion, ContractTypes3D::fromContract(filter), found);
    writeHits(hits, found);
}

void LentSimulation3D::collideShape(const Simulation3DClient::PlacedShape& placed, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) {
    thread_local std::vector<Simulation3D::Hit> found;
    const std::shared_ptr<const CollisionShape3D> shape = LentShape3D::find(placed.shape);
    simulation->collideShape(*shape, ContractTypes3D::fromContract(placed.transform), ContractTypes3D::fromContract(filter), found);
    writeHits(hits, found);
}

void LentSimulation3D::collideContacts(const Simulation3DClient::PlacedShape& placed, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) {
    thread_local std::vector<Simulation3D::Hit> found;
    const std::shared_ptr<const CollisionShape3D> shape = LentShape3D::find(placed.shape);
    simulation->collideContacts(*shape, ContractTypes3D::fromContract(placed.transform), ContractTypes3D::fromContract(filter), found);
    writeHits(hits, found);
}

void LentSimulation3D::queryPoint(haylen::math::Vec3 point, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) {
    thread_local std::vector<Simulation3D::BodyId> found;
    simulation->queryPoint(point, ContractTypes3D::fromContract(filter), found);
    writeBodies(bodies, found);
}

void LentSimulation3D::querySphere(const Simulation3DClient::Sphere& sphere, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) {
    thread_local std::vector<Simulation3D::BodyId> found;
    simulation->querySphere({.center = sphere.center, .radius = sphere.radius}, ContractTypes3D::fromContract(filter), found);
    writeBodies(bodies, found);
}

void LentSimulation3D::queryBox(haylen::math::Box3D box, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) {
    thread_local std::vector<Simulation3D::BodyId> found;
    simulation->queryBox(box, ContractTypes3D::fromContract(filter), found);
    writeBodies(bodies, found);
}

void LentSimulation3D::release() noexcept {
    delete this;
}

void LentSimulation3D::writeHits(HaylenSink sink, std::vector<Simulation3D::Hit>& found) {
    core::SinkList::write(found, [sink](const Simulation3D::Hit& hit) { ContractTypes3D::write(sink, ContractTypes3D::toContract(hit)); });
}

void LentSimulation3D::writeBodies(HaylenSink sink, std::vector<Simulation3D::BodyId>& found) {
    core::SinkList::write(found, [sink](Simulation3D::BodyId id) { ContractTypes3D::write(sink, Simulation3DClient::BodyEntry{.body = id}); });
}

// The floats of a view that the world sized for the call.
std::span<float> LentSimulation3D::floatsOf(varn_dataview* view) noexcept {
    const varn::dataview::DataView shared = varn::dataview::DataView::share(view);
    return {reinterpret_cast<float*>(shared.data()), shared.size() / sizeof(float)};
}

} // namespace haylen::physics3d
