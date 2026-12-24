#include "3d/physics/ContractSimulation3D.hpp"

#include <algorithm>
#include <variant>

#include "3d/physics/ContractCharacterMotion3D.hpp"
#include "3d/physics/ContractRigidCharacterMotion3D.hpp"
#include "3d/physics/ContractShape3D.hpp"
#include "3d/physics/ContractSoftBodyShape3D.hpp"
#include "3d/physics/ContractTrackedVehicleMotion3D.hpp"
#include "3d/physics/ContractWheeledVehicleMotion3D.hpp"
#include "3d/physics/LentContactFilter3D.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics3d {

ContractSimulation3D::ContractSimulation3D(Simulation3DClient simulation, std::string_view backend, const PhysicsCapabilities3D& named, std::string_view described) : client(simulation), backendName(backend), backendDescribed(described), capabilities(named) {}

// The simulation ends before the shapes it held, so the plugin never reads a shape that the world let go.
ContractSimulation3D::~ContractSimulation3D() {
    client.release();
}

void ContractSimulation3D::require(bool named, std::string_view lacks) const {
    core::ContractCapabilities::require(named, backendDescribed, lacks);
}

void ContractSimulation3D::trackBody(BodyId id, const std::shared_ptr<const CollisionShape3D>& shape) {
    BodyShape body{.shape = shape, .children = {}, .copy = nullptr};
    if (shape->getKind() == CollisionShape3D::Kind::MutableCompound) {
        body.children = std::get<CollisionShape3D::MutableCompound>(shape->getGeometry()).children;
    }

    bodies.insert_or_assign(id, std::move(body));
}

void ContractSimulation3D::forgetBody(BodyId id) noexcept {
    bodies.erase(id);
}

// The events are read once after the step into storage that the next step reuses.
Simulation3D::StepReport ContractSimulation3D::step(float deltaSeconds) {
    const Simulation3DClient::StepReport report = client.step(deltaSeconds);
    readEvents();
    return ContractTypes3D::fromContract(report);
}

std::span<const Simulation3D::Event> ContractSimulation3D::getEvents() const noexcept {
    return events;
}

// The plugin takes the new handler before the one it had ends.
void ContractSimulation3D::setContactHandler(ContactHandler* handler) {
    if (handler == nullptr && contactFilter == nullptr) {
        return;
    }

    require(capabilities.contactFilter, Simulation3DClient::kWithoutContactFilter);
    if (handler == nullptr) {
        client.setContactFilter(ContactFilter3DClient());
        contactFilter.reset();
        return;
    }

    auto lent = std::make_unique<LentContactFilter3D>(*handler);
    client.setContactFilter(lent->getClient());
    contactFilter = std::move(lent);
}

void ContractSimulation3D::configure(const WorldSettings3D& settings) {
    client.configure(ContractTypes3D::toContract(settings));
}

WorldStats3D ContractSimulation3D::getStats() const {
    return ContractTypes3D::fromContract(client.getStats());
}

void ContractSimulation3D::drawDebug(const debug::DebugDrawClient& target) {
    require(capabilities.debugDrawing, Simulation3DClient::kWithoutDebugDrawing);
    client.drawDebug(target);
}

void ContractSimulation3D::shiftOrigin(math::Vec3 offset) {
    require(capabilities.originShift, Simulation3DClient::kWithoutOriginShift);
    client.shiftOrigin(offset);
}

std::uint64_t ContractSimulation3D::computeStateHash() const {
    require(capabilities.snapshots, Simulation3DClient::kWithoutSnapshots);
    return client.computeStateHash();
}

void ContractSimulation3D::saveState(std::vector<std::byte>& bytes) const {
    require(capabilities.snapshots, Simulation3DClient::kWithoutSnapshots);
    client.saveState(ContractTypes3D::appendBytesTo(bytes));
}

// A restored state brings back the contacts that the events follow, so the events are read again.
bool ContractSimulation3D::restoreState(std::span<const std::byte> bytes) {
    require(capabilities.snapshots, Simulation3DClient::kWithoutSnapshots);
    const bool restored = client.restoreState(bytes);
    readEvents();
    return restored;
}

std::uint64_t ContractSimulation3D::computeLayoutHash() const {
    require(capabilities.snapshots, Simulation3DClient::kWithoutSnapshots);
    return client.computeLayoutHash();
}

std::optional<Simulation3D::BodyId> ContractSimulation3D::addBody(const Body3D::Options& options) {
    const Body3D::Options plain;
    require(capabilities.motionLocks || options.locks == plain.locks, Simulation3DClient::kWithoutMotionLocks);
    require(capabilities.motionQuality || options.motionQuality == plain.motionQuality, Simulation3DClient::kWithoutMotionQuality);
    require(capabilities.combineRules || (options.frictionCombine == plain.frictionCombine && options.restitutionCombine == plain.restitutionCombine), Simulation3DClient::kWithoutCombineRules);
    const Simulation3DClient::BodyOptions crossing = ContractTypes3D::toContract(options);
    const HaylenHandle id = core::ContractError::asInvalidArgument([this, &crossing] { return client.addBody(crossing); });
    if (id == 0) {
        return std::nullopt;
    }

    trackBody(id, options.shape);
    return id;
}

void ContractSimulation3D::destroyBody(BodyId id) {
    client.destroyBody(id);
    forgetBody(id);
}

bool ContractSimulation3D::isBodyValid(BodyId id) const noexcept {
    return client.isBodyValid(id);
}

Simulation3D::BodyOwner ContractSimulation3D::getBodyOwner(BodyId id) const noexcept {
    return ContractTypes3D::toEnum<BodyOwner>(client.getBodyOwner(id));
}

void ContractSimulation3D::setBodyOwner(BodyId id, BodyOwner owner) {
    client.setBodyOwner(id, ContractTypes3D::toEnum<Simulation3DClient::BodyOwner>(owner));
}

std::size_t ContractSimulation3D::getBodySlot(BodyId id) const noexcept {
    return static_cast<std::size_t>(client.getBodySlot(id));
}

Body3D::Type ContractSimulation3D::getBodyType(BodyId id) const {
    return ContractTypes3D::toEnum<Body3D::Type>(client.getBodyType(id));
}

void ContractSimulation3D::setBodyType(BodyId id, Body3D::Type value) {
    client.setBodyType(id, ContractTypes3D::toEnum<Simulation3DClient::BodyType>(value));
}

Body3D::MotionQuality ContractSimulation3D::getMotionQuality(BodyId id) const {
    return ContractTypes3D::toEnum<Body3D::MotionQuality>(client.getMotionQuality(id));
}

void ContractSimulation3D::setMotionQuality(BodyId id, Body3D::MotionQuality value) {
    require(capabilities.motionQuality || value == Body3D::MotionQuality::Discrete, Simulation3DClient::kWithoutMotionQuality);
    if (!capabilities.motionQuality) {
        return;
    }

    client.setMotionQuality(id, ContractTypes3D::toEnum<Simulation3DClient::MotionQuality>(value));
}

Body3D::MotionLocks ContractSimulation3D::getMotionLocks(BodyId id) const {
    return ContractTypes3D::fromContract(client.getMotionLocks(id));
}

void ContractSimulation3D::setMotionLocks(BodyId id, const Body3D::MotionLocks& value) {
    require(capabilities.motionLocks || value == Body3D::MotionLocks{}, Simulation3DClient::kWithoutMotionLocks);
    if (!capabilities.motionLocks) {
        return;
    }

    client.setMotionLocks(id, ContractTypes3D::toContract(value));
}

Body3D::Transform ContractSimulation3D::getBodyTransform(BodyId id) const {
    return ContractTypes3D::fromContract(client.getBodyTransform(id));
}

void ContractSimulation3D::setBodyTransform(BodyId id, const Body3D::Transform& value) {
    client.setBodyTransform(id, ContractTypes3D::toContract(value));
}

void ContractSimulation3D::moveBody(BodyId id, const Body3D::Transform& target, float seconds) {
    client.moveBody(id, ContractTypes3D::toContract(target), seconds);
}

void ContractSimulation3D::readBodyTransforms(std::span<const BodyId> ids, std::span<float> values) const {
    client.readBodyTransforms(ids, lendFloats(values.size()));
    std::copy_n(floats.begin(), values.size(), values.begin());
}

void ContractSimulation3D::writeBodyTransforms(std::span<const BodyId> ids, std::span<const float> values) {
    varn_dataview* view = lendFloats(values.size());
    std::ranges::copy(values, floats.begin());
    client.writeBodyTransforms(ids, view);
}

math::Vec3 ContractSimulation3D::getBodyVector(BodyId id, Body3D::Vector which) const {
    return client.getBodyVector(id, ContractTypes3D::toEnum<Simulation3DClient::BodyVector>(which));
}

void ContractSimulation3D::setBodyVector(BodyId id, Body3D::Vector which, math::Vec3 value) {
    client.setBodyVector(id, ContractTypes3D::toEnum<Simulation3DClient::BodyVector>(which), value);
}

float ContractSimulation3D::getBodyValue(BodyId id, Body3D::Value which) const {
    return client.getBodyValue(id, ContractTypes3D::toEnum<Simulation3DClient::BodyValue>(which));
}

void ContractSimulation3D::setBodyValue(BodyId id, Body3D::Value which, float value) {
    client.setBodyValue(id, ContractTypes3D::toEnum<Simulation3DClient::BodyValue>(which), value);
}

bool ContractSimulation3D::hasBodyFlag(BodyId id, Body3D::Flag which) const {
    return client.hasBodyFlag(id, ContractTypes3D::toEnum<Simulation3DClient::BodyFlag>(which));
}

void ContractSimulation3D::setBodyFlag(BodyId id, Body3D::Flag which, bool value) {
    const auto flag = ContractTypes3D::toEnum<Simulation3DClient::BodyFlag>(which);
    if (value) {
        client.enableBodyFlag(id, flag);
        return;
    }

    client.disableBodyFlag(id, flag);
}

Body3D::CombineRule ContractSimulation3D::getCombineRule(BodyId id, Body3D::Material which) const {
    return ContractTypes3D::toEnum<Body3D::CombineRule>(client.getCombineRule(id, ContractTypes3D::toEnum<Simulation3DClient::BodyMaterial>(which)));
}

void ContractSimulation3D::setCombineRule(BodyId id, Body3D::Material which, Body3D::CombineRule value) {
    require(capabilities.combineRules || value == Body3D::CombineRule::Average, Simulation3DClient::kWithoutCombineRules);
    if (!capabilities.combineRules) {
        return;
    }

    client.setCombineRule(id, ContractTypes3D::toEnum<Simulation3DClient::BodyMaterial>(which), ContractTypes3D::toEnum<Simulation3DClient::CombineRule>(value));
}

void ContractSimulation3D::resetMass(BodyId id) {
    client.resetMass(id);
}

math::Vec3 ContractSimulation3D::getVelocityAt(BodyId id, math::Vec3 point) const {
    if (static_cast<const HaylenPhysics3DSimulation3DTable*>(client.getObject().table)->getVelocityAt != nullptr) {
        return client.getVelocityAt(id, point);
    }

    const math::Vec3 arm = point - getBodyVector(id, Body3D::Vector::WorldCenter);
    return getBodyVector(id, Body3D::Vector::LinearVelocity) + math::Vec3::cross(getBodyVector(id, Body3D::Vector::AngularVelocity), arm);
}

math::Mat3 ContractSimulation3D::getBodyInverseInertia(BodyId id) const {
    require(capabilities.articulations, Simulation3DClient::kWithoutArticulations);
    return client.getBodyInverseInertia(id);
}

void ContractSimulation3D::pushBody(BodyId id, Body3D::Push which, math::Vec3 value, std::optional<math::Vec3> point, bool wake) {
    const Simulation3DClient::Push push{.kind = ContractTypes3D::toEnum<Simulation3DClient::PushKind>(which), .value = value, .hasPoint = point.has_value(), .point = point.value_or(math::Vec3{}), .wake = wake};
    client.pushBody(id, push);
}

math::Box3D ContractSimulation3D::getBodyBounds(BodyId id) const {
    return client.getBodyBounds(id);
}

bool ContractSimulation3D::applyBuoyancy(BodyId id, const Body3D::Water& water, math::Vec3 gravity, float deltaSeconds, bool wake) {
    require(capabilities.buoyancy, Simulation3DClient::kWithoutBuoyancy);
    const Simulation3DClient::Water crossing{
        .surface = water.surface,
        .normal = water.normal,
        .buoyancy = water.buoyancy,
        .linearDrag = water.linearDrag,
        .angularDrag = water.angularDrag,
        .flow = water.flow,
        .gravity = gravity,
        .deltaSeconds = deltaSeconds,
        .wake = wake,
    };
    return client.applyBuoyancy(id, crossing);
}

Simulation3D::Forces ContractSimulation3D::takeBodyForces(BodyId id) {
    require(capabilities.articulations, Simulation3DClient::kWithoutArticulations);
    return ContractTypes3D::fromContract(client.takeBodyForces(id));
}

void ContractSimulation3D::addIgnoredPair(BodyId first, BodyId second) {
    require(capabilities.ignoredPairs, Simulation3DClient::kWithoutIgnoredPairs);
    client.addIgnoredPair(first, second);
}

void ContractSimulation3D::removeIgnoredPair(BodyId first, BodyId second) {
    client.removeIgnoredPair(first, second);
}

void ContractSimulation3D::readJointRows(BodyId body, std::vector<JointRow>& rows) const {
    require(capabilities.articulations, Simulation3DClient::kWithoutArticulations);
    rows.clear();
    client.readJointRows(body, ContractTypes3D::appendTo<Simulation3DClient::JointRow>(rows));
}

void ContractSimulation3D::markJointSolved(JointId id, const Forces& load) {
    require(capabilities.articulations, Simulation3DClient::kWithoutArticulations);
    client.markJointSolved(id, ContractTypes3D::toContract(load));
}

Body3D::Events ContractSimulation3D::getBodyEvents(BodyId id) const {
    return ContractTypes3D::fromContract(client.getBodyEvents(id));
}

void ContractSimulation3D::setBodyEvents(BodyId id, const Body3D::Events& value) {
    client.setBodyEvents(id, ContractTypes3D::toContract(value));
}

CollisionFilter3D ContractSimulation3D::getBodyFilter(BodyId id) const {
    return ContractTypes3D::fromContract(client.getBodyFilter(id));
}

void ContractSimulation3D::setBodyFilter(BodyId id, const CollisionFilter3D& value) {
    client.setBodyFilter(id, ContractTypes3D::toContract(value));
}

// The own copy of a mutable compound is the shape of the plugin with the children that the body holds now, made again after they change.
std::shared_ptr<const CollisionShape3D> ContractSimulation3D::getBodyShape(BodyId id) const {
    const BodyShape& body = bodies.at(id);
    if (body.shape->getKind() != CollisionShape3D::Kind::MutableCompound) {
        return body.shape;
    }

    if (!body.copy) {
        const CollisionShape3D::Settings held{.geometry = CollisionShape3D::MutableCompound{.children = body.children}};
        body.copy = std::make_shared<const ContractShape3D>(client.getBodyShape(id), held, backendName);
    }

    return body.copy;
}

void ContractSimulation3D::setBodyShape(BodyId id, const std::shared_ptr<const CollisionShape3D>& value, const std::optional<math::Box3D>& changed) {
    const Simulation3DClient::ShapeChange change{.hasBox = changed.has_value(), .box = changed.value_or(math::Box3D{})};
    core::ContractError::asInvalidArgument([this, id, &value, &change] { client.setBodyShape(id, ContractShape3D::clientOf(value), change); });
    trackBody(id, value);
}

std::size_t ContractSimulation3D::getChildCount(BodyId id) const {
    return static_cast<std::size_t>(client.getChildCount(id));
}

std::size_t ContractSimulation3D::addChild(BodyId id, const CollisionShape3D::Child& child) {
    require(capabilities.mutableCompounds, Simulation3DClient::kWithoutMutableCompounds);
    const ShapeChild3D crossing{.shape = ContractShape3D::clientOf(child.shape), .position = child.position, .rotation = child.rotation};
    const std::uint64_t index = core::ContractError::asInvalidArgument([this, id, &crossing] { return client.addChild(id, crossing); });
    BodyShape& body = bodies.at(id);
    body.children.push_back(child);
    body.copy.reset();
    return static_cast<std::size_t>(index);
}

void ContractSimulation3D::removeChild(BodyId id, std::size_t index) {
    require(capabilities.mutableCompounds, Simulation3DClient::kWithoutMutableCompounds);
    client.removeChild(id, index);
    BodyShape& body = bodies.at(id);
    body.children.erase(body.children.begin() + static_cast<std::ptrdiff_t>(index));
    body.copy.reset();
}

void ContractSimulation3D::setChildTransform(BodyId id, std::size_t index, const Body3D::Transform& value) {
    require(capabilities.mutableCompounds, Simulation3DClient::kWithoutMutableCompounds);
    client.setChildTransform(id, index, ContractTypes3D::toContract(value));
    BodyShape& body = bodies.at(id);
    body.children[index].position = value.position;
    body.children[index].rotation = value.rotation;
    body.copy.reset();
}

Simulation3D::JointId ContractSimulation3D::addJoint(Joint3D::Type type, BodyId first, std::optional<BodyId> second, const Joint3D::Options& options) {
    require(capabilities.joints, Simulation3DClient::kWithoutJoints);
    const Simulation3DClient::JointOptions crossing = ContractTypes3D::toContract(type, first, second, options, jointLists);
    return core::ContractError::asInvalidArgument([this, &crossing] { return client.addJoint(crossing); });
}

void ContractSimulation3D::destroyJoint(JointId id) {
    client.destroyJoint(id);
}

bool ContractSimulation3D::isJointValid(JointId id) const noexcept {
    return client.isJointValid(id);
}

Joint3D::Type ContractSimulation3D::getJointType(JointId id) const {
    return ContractTypes3D::toEnum<Joint3D::Type>(client.getJointType(id));
}

std::pair<Simulation3D::BodyId, std::optional<Simulation3D::BodyId>> ContractSimulation3D::getJointBodies(JointId id) const {
    const Simulation3DClient::JointBodies joined = client.getJointBodies(id);
    if (joined.second == 0) {
        return {joined.first, std::nullopt};
    }

    return {joined.first, joined.second};
}

bool ContractSimulation3D::isJointEnabled(JointId id) const {
    return client.isJointEnabled(id);
}

void ContractSimulation3D::setJointEnabled(JointId id, bool value) {
    if (value) {
        client.enableJoint(id);
        return;
    }

    client.disableJoint(id);
}

int ContractSimulation3D::getJointPriority(JointId id) const {
    return client.getJointPriority(id);
}

void ContractSimulation3D::setJointPriority(JointId id, int value) {
    client.setJointPriority(id, value);
}

Joint3D::Load ContractSimulation3D::getJointLoad(JointId id) const {
    return ContractTypes3D::fromContract(client.getJointLoad(id));
}

float ContractSimulation3D::getJointValue(JointId id, Joint3D::Value which) const {
    return client.getJointValue(id, ContractTypes3D::toEnum<Simulation3DClient::JointValue>(which));
}

void ContractSimulation3D::setJointValue(JointId id, Joint3D::Value which, float value) {
    client.setJointValue(id, ContractTypes3D::toEnum<Simulation3DClient::JointValue>(which), value);
}

void ContractSimulation3D::setJointLimits(JointId id, float lower, float upper) {
    client.setJointLimits(id, lower, upper);
}

Joint3D::Spring ContractSimulation3D::getLimitSpring(JointId id) const {
    return ContractTypes3D::fromContract(client.getLimitSpring(id));
}

void ContractSimulation3D::setLimitSpring(JointId id, const Joint3D::Spring& value) {
    client.setLimitSpring(id, ContractTypes3D::toContract(value));
}

Joint3D::Motor ContractSimulation3D::getJointMotor(JointId id, Joint3D::MotorSlot slot) const {
    return ContractTypes3D::fromContract(client.getJointMotor(id, ContractTypes3D::toEnum<Simulation3DClient::MotorSlot>(slot)));
}

void ContractSimulation3D::setJointMotor(JointId id, Joint3D::MotorSlot slot, const Joint3D::Motor& value) {
    client.setJointMotor(id, ContractTypes3D::toEnum<Simulation3DClient::MotorSlot>(slot), ContractTypes3D::toContract(value));
}

math::Quat ContractSimulation3D::getTargetRotation(JointId id) const {
    require(capabilities.jointDrives, Simulation3DClient::kWithoutJointDrives);
    return client.getTargetRotation(id);
}

void ContractSimulation3D::setTargetRotation(JointId id, const math::Quat& value) {
    require(capabilities.jointDrives, Simulation3DClient::kWithoutJointDrives);
    client.setTargetRotation(id, value);
}

math::Vec3 ContractSimulation3D::getTargetAngularVelocity(JointId id) const {
    require(capabilities.jointDrives, Simulation3DClient::kWithoutJointDrives);
    return client.getTargetAngularVelocity(id);
}

void ContractSimulation3D::setTargetAngularVelocity(JointId id, math::Vec3 value) {
    require(capabilities.jointDrives, Simulation3DClient::kWithoutJointDrives);
    client.setTargetAngularVelocity(id, value);
}

Joint3D::AxisSettings ContractSimulation3D::getJointAxis(JointId id, Joint3D::Axis axis) const {
    require(capabilities.jointDrives, Simulation3DClient::kWithoutJointDrives);
    return ContractTypes3D::fromContract(client.getJointAxis(id, ContractTypes3D::toEnum<Simulation3DClient::JointAxis>(axis)));
}

void ContractSimulation3D::setJointAxis(JointId id, Joint3D::Axis axis, const Joint3D::AxisSettings& value) {
    require(capabilities.jointDrives, Simulation3DClient::kWithoutJointDrives);
    client.setJointAxis(id, ContractTypes3D::toEnum<Simulation3DClient::JointAxis>(axis), ContractTypes3D::toContract(value));
}

std::unique_ptr<CharacterMotion3D> ContractSimulation3D::createCharacter(const Character3D::Options& options) {
    require(capabilities.characters, Simulation3DClient::kWithoutCharacters);
    const CharacterMotion3DClient::Options crossing = ContractTypes3D::toContract(options);
    const CharacterMotion3DClient motion = core::ContractError::asInvalidArgument([this, &crossing] { return client.createCharacter(crossing); });
    return std::make_unique<ContractCharacterMotion3D>(motion, *this, options);
}

std::unique_ptr<RigidCharacterMotion3D> ContractSimulation3D::createRigidCharacter(const RigidCharacter3D::Options& options) {
    require(capabilities.rigidCharacters, Simulation3DClient::kWithoutRigidCharacters);
    const RigidCharacterMotion3DClient::Options crossing = ContractTypes3D::toContract(options);
    const RigidCharacterMotion3DClient motion = core::ContractError::asInvalidArgument([this, &crossing] { return client.createRigidCharacter(crossing); });
    return std::make_unique<ContractRigidCharacterMotion3D>(motion, *this, options.shape);
}

std::unique_ptr<WheeledVehicleMotion3D> ContractSimulation3D::createWheeledVehicle(BodyId chassis, const WheeledVehicle3D::Options& options) {
    require(capabilities.wheeledVehicles, Simulation3DClient::kWithoutWheeledVehicles);
    ContractTypes3D::WheeledLists lists;
    const WheeledVehicleMotion3DClient::Options crossing = ContractTypes3D::toContract(options, lists);
    const WheeledVehicleMotion3DClient motion = core::ContractError::asInvalidArgument([this, chassis, &crossing] { return client.createWheeledVehicle(chassis, crossing); });
    return std::make_unique<ContractWheeledVehicleMotion3D>(motion);
}

std::unique_ptr<TrackedVehicleMotion3D> ContractSimulation3D::createTrackedVehicle(BodyId chassis, const TrackedVehicle3D::Options& options) {
    require(capabilities.trackedVehicles, Simulation3DClient::kWithoutTrackedVehicles);
    ContractTypes3D::TrackedLists lists;
    const TrackedVehicleMotion3DClient::Options crossing = ContractTypes3D::toContract(options, lists);
    const TrackedVehicleMotion3DClient motion = core::ContractError::asInvalidArgument([this, chassis, &crossing] { return client.createTrackedVehicle(chassis, crossing); });
    return std::make_unique<ContractTrackedVehicleMotion3D>(motion);
}

std::optional<Simulation3D::SoftBodyId> ContractSimulation3D::addSoftBody(const SoftBody3D::Options& options) {
    require(capabilities.softBodies, Simulation3DClient::kWithoutSoftBodies);
    const Simulation3DClient::SoftBodyOptions crossing = ContractTypes3D::toContract(options);
    const HaylenHandle id = core::ContractError::asInvalidArgument([this, &crossing] { return client.addSoftBody(crossing); });
    if (id == 0) {
        return std::nullopt;
    }

    softBodies.insert_or_assign(id, options.shape);
    return id;
}

void ContractSimulation3D::destroySoftBody(SoftBodyId id) {
    client.destroySoftBody(id);
    softBodies.erase(id);
}

bool ContractSimulation3D::isSoftBodyValid(SoftBodyId id) const noexcept {
    return client.isSoftBodyValid(id);
}

std::shared_ptr<const SoftBodyShape3D> ContractSimulation3D::getSoftBodyShape(SoftBodyId id) const {
    return softBodies.at(id);
}

math::Box3D ContractSimulation3D::getSoftBodyBounds(SoftBodyId id) const {
    return client.getSoftBodyBounds(id);
}

bool ContractSimulation3D::isSoftBodyAwake(SoftBodyId id) const {
    return client.isSoftBodyAwake(id);
}

void ContractSimulation3D::setSoftBodyAwake(SoftBodyId id, bool value) {
    if (value) {
        client.wakeSoftBody(id);
        return;
    }

    client.sleepSoftBody(id);
}

int ContractSimulation3D::getSoftBodyIterations(SoftBodyId id) const {
    return client.getSoftBodyIterations(id);
}

void ContractSimulation3D::setSoftBodyIterations(SoftBodyId id, int value) {
    client.setSoftBodyIterations(id, value);
}

float ContractSimulation3D::getSoftBodyValue(SoftBodyId id, SoftBody3D::Value which) const {
    return client.getSoftBodyValue(id, ContractTypes3D::toEnum<Simulation3DClient::SoftBodyValue>(which));
}

void ContractSimulation3D::setSoftBodyValue(SoftBodyId id, SoftBody3D::Value which, float value) {
    client.setSoftBodyValue(id, ContractTypes3D::toEnum<Simulation3DClient::SoftBodyValue>(which), value);
}

CollisionFilter3D ContractSimulation3D::getSoftBodyFilter(SoftBodyId id) const {
    return ContractTypes3D::fromContract(client.getSoftBodyFilter(id));
}

void ContractSimulation3D::setSoftBodyFilter(SoftBodyId id, const CollisionFilter3D& value) {
    client.setSoftBodyFilter(id, ContractTypes3D::toContract(value));
}

void ContractSimulation3D::readSoftBodyVertices(SoftBodyId id, SoftBody3D::VertexData which, std::span<float> values) const {
    client.readSoftBodyVertices(id, ContractTypes3D::toEnum<Simulation3DClient::VertexData>(which), lendFloats(values.size()));
    std::copy_n(floats.begin(), values.size(), values.begin());
}

void ContractSimulation3D::writeSoftBodyVelocities(SoftBodyId id, std::span<const float> values) {
    varn_dataview* view = lendFloats(values.size());
    std::ranges::copy(values, floats.begin());
    client.writeSoftBodyVelocities(id, view);
}

bool ContractSimulation3D::isSoftBodyVertexPinned(SoftBodyId id, std::uint32_t vertex) const {
    return client.isSoftBodyVertexPinned(id, vertex);
}

void ContractSimulation3D::setSoftBodyVertexPinned(SoftBodyId id, std::uint32_t vertex, bool value) {
    if (value) {
        client.pinSoftBodyVertex(id, vertex);
        return;
    }

    client.unpinSoftBodyVertex(id, vertex);
}

void ContractSimulation3D::moveSoftBodyVertex(SoftBodyId id, std::uint32_t vertex, math::Vec3 target, float seconds) {
    client.moveSoftBodyVertex(id, vertex, target, seconds);
}

void ContractSimulation3D::blowSoftBody(SoftBodyId id, math::Vec3 air, float drag, bool acceleration, float deltaSeconds) {
    client.blowSoftBody(id, {.velocity = air, .drag = drag, .acceleration = acceleration, .deltaSeconds = deltaSeconds});
}

// The matrices cross from storage that the next skin reuses.
void ContractSimulation3D::skinSoftBody(SoftBodyId id, std::span<const math::Mat4> matrices, bool hard) {
    skin.clear();
    for (const math::Mat4& matrix : matrices) {
        skin.push_back(core::ContractValues::toC(matrix));
    }

    client.skinSoftBody(id, {.matrices = skin, .hard = hard});
}

void ContractSimulation3D::collectSoftBodies(const math::Box3D& box, std::uint32_t mask, std::vector<SoftBodyId>& ids) const {
    ids.clear();
    client.collectSoftBodies(box, mask, ContractTypes3D::appendTo<Simulation3DClient::SoftBodyEntry>(ids));
}

void ContractSimulation3D::collectActiveBodies(std::vector<BodyId>& ids) const {
    ids.clear();
    client.collectActiveBodies(ContractTypes3D::appendTo<Simulation3DClient::BodyEntry>(ids));
}

void ContractSimulation3D::collectBodies(std::vector<BodyId>& ids) const {
    ids.clear();
    client.collectBodies(ContractTypes3D::appendTo<Simulation3DClient::BodyEntry>(ids));
}

void ContractSimulation3D::collectJoints(std::vector<JointId>& ids) const {
    ids.clear();
    client.collectJoints(ContractTypes3D::appendTo<Simulation3DClient::JointEntry>(ids));
}

math::Box3D ContractSimulation3D::getBounds() const {
    return client.getBounds();
}

std::optional<Simulation3D::Hit> ContractSimulation3D::castRay(const math::Ray3D& ray, Collect collect, const QueryFilter& filter) const {
    require(capabilities.rayQueries, Simulation3DClient::kWithoutRayQueries);
    const Simulation3DClient::Hit hit = client.castRay(ContractTypes3D::toContract(ray), ContractTypes3D::toEnum<Simulation3DClient::Collect>(collect), ContractTypes3D::toContract(filter));
    if (!hit.found) {
        return std::nullopt;
    }

    return ContractTypes3D::fromContract(hit);
}

void ContractSimulation3D::castRayAll(const math::Ray3D& ray, const QueryFilter& filter, std::vector<Hit>& hits) const {
    require(capabilities.rayQueries, Simulation3DClient::kWithoutRayQueries);
    hits.clear();
    client.castRayAll(ContractTypes3D::toContract(ray), ContractTypes3D::toContract(filter), ContractTypes3D::appendTo<Simulation3DClient::Hit>(hits));
}

std::optional<Simulation3D::Hit> ContractSimulation3D::castShape(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, Collect collect, const QueryFilter& filter) const {
    require(capabilities.shapeQueries, Simulation3DClient::kWithoutShapeQueries);
    const Simulation3DClient::ShapeCast cast{.shape = ContractShape3D::clientOf(shape), .start = ContractTypes3D::toContract(start), .motion = motion};
    const Simulation3DClient::Hit hit = client.castShape(cast, ContractTypes3D::toEnum<Simulation3DClient::Collect>(collect), ContractTypes3D::toContract(filter));
    if (!hit.found) {
        return std::nullopt;
    }

    return ContractTypes3D::fromContract(hit);
}

void ContractSimulation3D::castShapeAll(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, const QueryFilter& filter, std::vector<Hit>& hits) const {
    require(capabilities.shapeQueries, Simulation3DClient::kWithoutShapeQueries);
    hits.clear();
    const Simulation3DClient::ShapeCast cast{.shape = ContractShape3D::clientOf(shape), .start = ContractTypes3D::toContract(start), .motion = motion};
    client.castShapeAll(cast, ContractTypes3D::toContract(filter), ContractTypes3D::appendTo<Simulation3DClient::Hit>(hits));
}

void ContractSimulation3D::collideShape(const CollisionShape3D& shape, const Body3D::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const {
    require(capabilities.shapeQueries, Simulation3DClient::kWithoutShapeQueries);
    hits.clear();
    const Simulation3DClient::PlacedShape placed{.shape = ContractShape3D::clientOf(shape), .transform = ContractTypes3D::toContract(transform)};
    client.collideShape(placed, ContractTypes3D::toContract(filter), ContractTypes3D::appendTo<Simulation3DClient::Hit>(hits));
}

void ContractSimulation3D::collideContacts(const CollisionShape3D& shape, const Body3D::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const {
    require(capabilities.articulations, Simulation3DClient::kWithoutArticulations);
    hits.clear();
    const Simulation3DClient::PlacedShape placed{.shape = ContractShape3D::clientOf(shape), .transform = ContractTypes3D::toContract(transform)};
    client.collideContacts(placed, ContractTypes3D::toContract(filter), ContractTypes3D::appendTo<Simulation3DClient::Hit>(hits));
}

void ContractSimulation3D::queryPoint(math::Vec3 point, const QueryFilter& filter, std::vector<BodyId>& found) const {
    require(capabilities.shapeQueries, Simulation3DClient::kWithoutShapeQueries);
    found.clear();
    client.queryPoint(point, ContractTypes3D::toContract(filter), ContractTypes3D::appendTo<Simulation3DClient::BodyEntry>(found));
}

void ContractSimulation3D::querySphere(const math::Sphere3D& sphere, const QueryFilter& filter, std::vector<BodyId>& found) const {
    require(capabilities.shapeQueries, Simulation3DClient::kWithoutShapeQueries);
    found.clear();
    client.querySphere({.center = sphere.center, .radius = sphere.radius}, ContractTypes3D::toContract(filter), ContractTypes3D::appendTo<Simulation3DClient::BodyEntry>(found));
}

void ContractSimulation3D::queryBox(const math::Box3D& box, const QueryFilter& filter, std::vector<BodyId>& found) const {
    require(capabilities.shapeQueries, Simulation3DClient::kWithoutShapeQueries);
    found.clear();
    client.queryBox(box, ContractTypes3D::toContract(filter), ContractTypes3D::appendTo<Simulation3DClient::BodyEntry>(found));
}

// The view is made again only when the floats grow, since it lends their storage.
varn_dataview* ContractSimulation3D::lendFloats(std::size_t count) const {
    if (floats.size() < count) {
        floats.resize(count);
        floatsView = varn::dataview::DataView::wrap(floats.data(), floats.size() * sizeof(float), {});
    }

    return floatsView.handle();
}

void ContractSimulation3D::readEvents() {
    events.clear();
    client.readEvents(ContractTypes3D::appendTo<ContactFilter3DClient::Contact>(events));
}

} // namespace haylen::physics3d
