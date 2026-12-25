#include "2d/physics/ContractSimulation2D.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <stdexcept>

#include "2d/physics/ContractCharacterMotion2D.hpp"
#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/LentContactFilter2D.hpp"
#include "2d/physics/Shapes2DService.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Fnv1a.hpp"

namespace haylen::physics2d {

ContractSimulation2D::ContractSimulation2D(Simulation2DClient simulation, Shapes2DService& lender, const PhysicsCapabilities2D& named, std::string described) noexcept : client(simulation), shapes(lender), capabilities(named), backend(std::move(described)) {}

// The simulation ends before the shapes it held, so the plugin never reads a shape that its loan left.
ContractSimulation2D::~ContractSimulation2D() {
    client.release();
    for (const auto& [id, body] : bodies) {
        shapes.endLoan(body.lent);
    }
}

void ContractSimulation2D::require(bool named, std::string_view lacks) const {
    core::ContractCapabilities::require(named, backend, lacks);
}

void ContractSimulation2D::requireShape(const PhysicsMaterial2D& material, const CollisionShape2D* shape) const {
    if (capabilities.oneWayPlatforms) {
        return;
    }

    bool oneWay = material.oneWay.has_value();
    if (shape != nullptr && shape->getKind() == CollisionShape2D::Kind::Compound) {
        const auto& children = std::get<CollisionShape2D::Compound>(shape->getGeometry()).children;
        oneWay = oneWay || std::ranges::any_of(children, [](const CollisionShape2D::Child& child) { return child.material && child.material->oneWay; });
    }

    require(!oneWay, Simulation2DClient::kWithoutOneWayPlatforms);
}

template <typename Call> void ContractSimulation2D::replaceShape(BodyId id, const std::shared_ptr<const CollisionShape2D>& shape, Call&& call) {
    const HaylenHandle lent = shapes.lend(shape);
    try {
        core::ContractError::asInvalidArgument([&call, lent] { call(lent); });
    } catch (...) {
        shapes.endLoan(lent);
        throw;
    }

    LentBody& body = bodies.at(id);
    shapes.endLoan(std::exchange(body.lent, lent));
}

// The breaks are read once after the step into storage that the next step reuses.
void ContractSimulation2D::step(float deltaSeconds) {
    client.step(deltaSeconds);
    breaks.clear();
    client.readJointBreaks(ContractTypes2D::appendTo<Simulation2DClient::Break>(breaks));
}

void ContractSimulation2D::readEvents(Event kind, std::vector<Contact>& contacts) const {
    contacts.clear();
    client.readEvents(ContractTypes2D::toEnum<Simulation2DClient::Event>(kind), ContractTypes2D::appendTo<ContactFilter2DClient::Contact>(contacts));
}

std::span<const Simulation2D::Break> ContractSimulation2D::getJointBreaks() const noexcept {
    return breaks;
}

void ContractSimulation2D::readMoves(std::vector<Move>& moves) const {
    moves.clear();
    client.readMoves(ContractTypes2D::appendTo<Simulation2DClient::Move>(moves));
}

// The plugin takes the new handler before the one it had ends.
void ContractSimulation2D::setContactHandler(ContactHandler* handler) {
    if (handler == nullptr && contactFilter == nullptr) {
        return;
    }

    require(capabilities.contactFilter, Simulation2DClient::kWithoutContactFilter);
    if (handler == nullptr) {
        client.setContactFilter(ContactFilter2DClient());
        contactFilter.reset();
        return;
    }

    auto lent = std::make_unique<LentContactFilter2D>(*handler);
    client.setContactFilter(lent->getClient());
    contactFilter = std::move(lent);
}

void ContractSimulation2D::configure(const WorldSettings2D& settings) {
    client.configure(ContractTypes2D::toContract(settings));
}

WorldSettings2D ContractSimulation2D::getSettings() const {
    return ContractTypes2D::fromContract(client.getSettings());
}

// The bodies wake in the order of their ids, so the same calls always wake them alike.
void ContractSimulation2D::wakeAll() {
    if (getTable().wakeAll != nullptr) {
        client.wakeAll();
        return;
    }

    std::vector<BodyId> sleeping;
    sleeping.reserve(bodies.size());
    for (const auto& [id, body] : bodies) {
        sleeping.push_back(id);
    }

    std::ranges::sort(sleeping);
    for (const BodyId id : sleeping) {
        client.enableBodyFlag(id, Simulation2DClient::BodyFlag::Awake);
    }
}

WorldStats2D ContractSimulation2D::getStats() const {
    return ContractTypes2D::fromContract(client.getStats());
}

std::size_t ContractSimulation2D::getActiveBodyCount() const {
    if (getTable().getActiveBodyCount == nullptr) {
        return static_cast<std::size_t>(getStats().activeBodies);
    }

    return static_cast<std::size_t>(client.getActiveBodyCount());
}

void ContractSimulation2D::drawDebug(const debug::DebugDrawClient& target) const {
    require(capabilities.debugDrawing, Simulation2DClient::kWithoutDebugDrawing);
    client.drawDebug(target);
}

std::uint64_t ContractSimulation2D::computeStateHash() const {
    require(capabilities.snapshots, Simulation2DClient::kWithoutSnapshots);
    return client.computeStateHash();
}

void ContractSimulation2D::saveState(std::vector<std::byte>& bytes) const {
    require(capabilities.snapshots, Simulation2DClient::kWithoutSnapshots);
    client.saveState(ContractTypes2D::appendBytesTo(bytes));
}

bool ContractSimulation2D::restoreState(std::span<const std::byte> bytes) {
    require(capabilities.snapshots, Simulation2DClient::kWithoutSnapshots);
    return client.restoreState(bytes);
}

std::uint64_t ContractSimulation2D::computeLayoutHash() const {
    require(capabilities.snapshots, Simulation2DClient::kWithoutSnapshots);
    core::Fnv1a<std::uint64_t> hash(client.computeLayoutHash());
    hash.mix(shapeChanges);
    return hash.getValue();
}

// The shape stays lent while the body has it, and a body that the plugin refuses lends nothing.
Simulation2D::BodyId ContractSimulation2D::addBody(const Body2D::Options& options) {
    require(capabilities.motionLocks || !(options.locks.x || options.locks.y || options.locks.rotation), Simulation2DClient::kWithoutMotionLocks);
    requireShape(options.material, options.shape.get());
    const HaylenHandle lent = shapes.lend(options.shape);
    Simulation2DClient::BodyOptions crossing = ContractTypes2D::toContract(options);
    crossing.shape = lent;

    BodyId id = 0;
    try {
        id = core::ContractError::asInvalidArgument([this, &crossing] { return client.addBody(crossing); });
    } catch (...) {
        shapes.endLoan(lent);
        throw;
    }

    const BodyShape shape{.shape = options.shape, .material = options.material, .filter = options.filter, .sensor = options.sensor, .events = options.events};
    bodies.insert_or_assign(id, LentBody{.shape = shape, .lent = lent, .fastRotation = options.fastRotation});
    return id;
}

void ContractSimulation2D::destroyBody(BodyId id) {
    client.destroyBody(id);
    const auto found = bodies.find(id);
    shapes.endLoan(found->second.lent);
    bodies.erase(found);
}

bool ContractSimulation2D::isBodyValid(BodyId id) const noexcept {
    return client.isBodyValid(id);
}

std::size_t ContractSimulation2D::getBodySlot(BodyId id) const noexcept {
    return static_cast<std::size_t>(client.getBodySlot(id));
}

Body2D::Type ContractSimulation2D::getBodyType(BodyId id) const {
    return ContractTypes2D::toEnum<Body2D::Type>(client.getBodyType(id));
}

void ContractSimulation2D::setBodyType(BodyId id, Body2D::Type value) {
    client.setBodyType(id, ContractTypes2D::toEnum<Simulation2DClient::BodyType>(value));
}

Body2D::Transform ContractSimulation2D::getBodyTransform(BodyId id) const {
    return ContractTypes2D::fromContract(client.getBodyTransform(id));
}

void ContractSimulation2D::setBodyTransform(BodyId id, const Body2D::Transform& value) {
    client.setBodyTransform(id, ContractTypes2D::toContract(value));
}

void ContractSimulation2D::moveBody(BodyId id, const Body2D::Transform& target, float seconds) {
    client.moveBody(id, ContractTypes2D::toContract(target), seconds);
}

math::Vec2 ContractSimulation2D::getBodyVector(BodyId id, BodyVector which) const {
    return client.getBodyVector(id, ContractTypes2D::toEnum<Simulation2DClient::BodyVector>(which));
}

void ContractSimulation2D::setBodyLinearVelocity(BodyId id, math::Vec2 value) {
    client.setBodyLinearVelocity(id, value);
}

float ContractSimulation2D::getBodyValue(BodyId id, BodyValue which) const {
    return client.getBodyValue(id, ContractTypes2D::toEnum<Simulation2DClient::BodyValue>(which));
}

void ContractSimulation2D::setBodyValue(BodyId id, BodyValue which, float value) {
    client.setBodyValue(id, ContractTypes2D::toEnum<Simulation2DClient::BodyValue>(which), value);
}

bool ContractSimulation2D::hasBodyFlag(BodyId id, BodyFlag which) const {
    return client.hasBodyFlag(id, ContractTypes2D::toEnum<Simulation2DClient::BodyFlag>(which));
}

void ContractSimulation2D::setBodyFlag(BodyId id, BodyFlag which, bool value) {
    const auto flag = ContractTypes2D::toEnum<Simulation2DClient::BodyFlag>(which);
    if (value) {
        client.enableBodyFlag(id, flag);
        return;
    }

    client.disableBodyFlag(id, flag);
}

bool ContractSimulation2D::hasFastRotation(BodyId id) const {
    return getTable().hasFastRotation != nullptr ? client.hasFastRotation(id) : bodies.at(id).fastRotation;
}

Body2D::MotionLocks ContractSimulation2D::getMotionLocks(BodyId id) const {
    return ContractTypes2D::fromContract(client.getMotionLocks(id));
}

void ContractSimulation2D::setMotionLocks(BodyId id, const Body2D::MotionLocks& value) {
    require(capabilities.motionLocks || !(value.x || value.y || value.rotation), Simulation2DClient::kWithoutMotionLocks);
    if (!capabilities.motionLocks) {
        return;
    }

    client.setMotionLocks(id, ContractTypes2D::toContract(value));
}

Body2D::MassData ContractSimulation2D::getMassData(BodyId id) const {
    return ContractTypes2D::fromContract(client.getMassData(id));
}

void ContractSimulation2D::setMassData(BodyId id, const Body2D::MassData& value) {
    require(capabilities.massSettings, Simulation2DClient::kWithoutMassSettings);
    client.setMassData(id, ContractTypes2D::toContract(value));
}

void ContractSimulation2D::resetMass(BodyId id) {
    require(capabilities.massSettings, Simulation2DClient::kWithoutMassSettings);
    client.resetMass(id);
}

math::Vec2 ContractSimulation2D::getVelocityAt(BodyId id, math::Vec2 point) const {
    if (getTable().getVelocityAt != nullptr) {
        return client.getVelocityAt(id, point);
    }

    const math::Vec2 arm = point - getBodyVector(id, BodyVector::WorldCenter);
    const float spin = getBodyValue(id, BodyValue::AngularVelocity);
    return getBodyVector(id, BodyVector::LinearVelocity) + math::Vec2{-spin * arm.y, spin * arm.x};
}

void ContractSimulation2D::pushBody(BodyId id, Push which, math::Vec2 value, std::optional<math::Vec2> point, bool wake) {
    const Simulation2DClient::Push push{.kind = ContractTypes2D::toEnum<Simulation2DClient::PushKind>(which), .value = value, .point = point.value_or(math::Vec2{}), .hasPoint = point.has_value(), .wake = wake};
    client.pushBody(id, push);
}

void ContractSimulation2D::turnBody(BodyId id, Push which, float value, bool wake) {
    client.turnBody(id, {.kind = ContractTypes2D::toEnum<Simulation2DClient::PushKind>(which), .value = value, .wake = wake});
}

void ContractSimulation2D::setDroppingThrough(BodyId id, float seconds) {
    require(capabilities.oneWayPlatforms, Simulation2DClient::kWithoutOneWayPlatforms);
    client.setDroppingThrough(id, seconds);
}

bool ContractSimulation2D::isDroppingThrough(BodyId id) const {
    return client.isDroppingThrough(id);
}

const Simulation2D::BodyShape& ContractSimulation2D::getBodyShape(BodyId id) const {
    return bodies.at(id).shape;
}

void ContractSimulation2D::setBodyShape(BodyId id, const BodyShape& value) {
    requireShape(value.material, value.shape.get());
    // clang-format off
    replaceShape(id, value.shape, [this, id, &value](HaylenHandle lent) {
        Simulation2DClient::BodyShape crossing = ContractTypes2D::toContract(value);
        crossing.shape = lent;
        client.setBodyShape(id, crossing);
    });
    // clang-format on
    shapeChanges += bodies.at(id).shape.shape != value.shape ? 1U : 0U;
    bodies.at(id).shape = value;
}

void ContractSimulation2D::addChild(BodyId id, const std::shared_ptr<const CollisionShape2D>& compound) {
    require(capabilities.mutableCompounds, Simulation2DClient::kWithoutMutableCompounds);
    replaceShape(id, compound, [this, id](HaylenHandle lent) { client.addChild(id, lent); });
    bodies.at(id).shape.shape = compound;
}

void ContractSimulation2D::removeChild(BodyId id, const std::shared_ptr<const CollisionShape2D>& compound, std::size_t index) {
    require(capabilities.mutableCompounds, Simulation2DClient::kWithoutMutableCompounds);
    replaceShape(id, compound, [this, id, index](HaylenHandle lent) { client.removeChild(id, lent, static_cast<std::uint32_t>(index)); });
    bodies.at(id).shape.shape = compound;
}

void ContractSimulation2D::collectOverlaps(BodyId id, std::vector<BodyId>& found) const {
    require(capabilities.contacts, Simulation2DClient::kWithoutContacts);
    found.clear();
    client.collectOverlaps(id, ContractTypes2D::appendTo<Simulation2DClient::BodyEntry>(found));
}

math::Rect2D ContractSimulation2D::getBodyBounds(BodyId id) const {
    return client.getBodyBounds(id);
}

void ContractSimulation2D::readBodyContacts(BodyId id, std::vector<Contact>& contacts) const {
    require(capabilities.contacts, Simulation2DClient::kWithoutContacts);
    contacts.clear();
    client.readBodyContacts(id, ContractTypes2D::appendTo<ContactFilter2DClient::Contact>(contacts));
}

bool ContractSimulation2D::isTouching(BodyId id) const {
    require(capabilities.contacts, Simulation2DClient::kWithoutContacts);
    return client.isTouching(id);
}

std::vector<Body2D::Outline> ContractSimulation2D::getBodyOutlines(BodyId id) const {
    require(capabilities.shapeParts, Simulation2DClient::kWithoutShapeParts);
    std::vector<Body2D::Outline> outlines;
    client.readBodyOutlines(id, ContractTypes2D::appendTo<Simulation2DClient::Outline>(outlines));
    return outlines;
}

void ContractSimulation2D::readParts(BodyId id, Space space, std::vector<Part>& parts) const {
    require(capabilities.shapeParts, Simulation2DClient::kWithoutShapeParts);
    parts.clear();
    client.readParts(id, ContractTypes2D::toEnum<Simulation2DClient::Space>(space), ContractTypes2D::appendTo<Simulation2DClient::Part>(parts));
}

void ContractSimulation2D::overlapParts(const math::Rect2D& rect, Space space, std::vector<Part>& parts) const {
    require(capabilities.shapeParts, Simulation2DClient::kWithoutShapeParts);
    parts.clear();
    client.overlapParts(rect, ContractTypes2D::toEnum<Simulation2DClient::Space>(space), ContractTypes2D::appendTo<Simulation2DClient::Part>(parts));
}

void ContractSimulation2D::applyWind(PartId id, math::Vec2 wind, float drag, float lift, bool wake) {
    require(capabilities.shapeParts, Simulation2DClient::kWithoutShapeParts);
    client.applyWind(id, {.wind = wind, .drag = drag, .lift = lift, .wake = wake});
}

std::optional<math::Vec2> ContractSimulation2D::getClosestPoint(BodyId id, math::Vec2 point) const {
    require(capabilities.shapeParts, Simulation2DClient::kWithoutShapeParts);
    const Simulation2DClient::ClosestPoint closest = client.getClosestPoint(id, point);
    if (!closest.found) {
        return std::nullopt;
    }

    return closest.point;
}

// The world checks the polygon, so its corners fit the storage on the stack.
bool ContractSimulation2D::isSolidPolygon(std::span<const math::Vec2> points) const {
    require(capabilities.shapeParts, Simulation2DClient::kWithoutShapeParts);
    if (points.size() > kMaxPolygonPoints) {
        throw std::invalid_argument(std::format("A convex part holds at most {} corners, and the polygon has {}.", kMaxPolygonPoints, points.size()));
    }

    ContractTypes2D::PartPoints corners{};
    for (std::size_t index = 0; index < points.size(); ++index) {
        corners[index] = core::ContractValues::toC(points[index]);
    }

    return client.isSolidPolygon(std::span(corners.data(), points.size()));
}

math::Vec2 ContractSimulation2D::toWorldPoint(BodyId id, math::Vec2 local) const {
    if (getTable().toWorldPoint != nullptr) {
        return client.toWorldPoint(id, local);
    }

    const Body2D::Transform transform = getBodyTransform(id);
    return transform.position + local.rotated(transform.rotation);
}

math::Vec2 ContractSimulation2D::toLocalPoint(BodyId id, math::Vec2 point) const {
    if (getTable().toLocalPoint != nullptr) {
        return client.toLocalPoint(id, point);
    }

    const Body2D::Transform transform = getBodyTransform(id);
    return (point - transform.position).rotated(-transform.rotation);
}

math::Vec2 ContractSimulation2D::toWorldVector(BodyId id, math::Vec2 local) const {
    return getTable().toWorldVector != nullptr ? client.toWorldVector(id, local) : local.rotated(getBodyTransform(id).rotation);
}

Simulation2D::JointId ContractSimulation2D::addJoint(Joint2D::Type type, BodyId first, std::optional<BodyId> second, const Joint2D::Options& options) {
    require(capabilities.joints, Simulation2DClient::kWithoutJoints);
    const Simulation2DClient::JointOptions crossing = ContractTypes2D::toContract(type, first, second, options);
    return core::ContractError::asInvalidArgument([this, &crossing] { return client.addJoint(crossing); });
}

void ContractSimulation2D::destroyJoint(JointId id) {
    client.destroyJoint(id);
}

bool ContractSimulation2D::isJointValid(JointId id) const noexcept {
    return client.isJointValid(id);
}

Joint2D::Type ContractSimulation2D::getJointType(JointId id) const {
    return ContractTypes2D::toEnum<Joint2D::Type>(client.getJointType(id));
}

std::pair<Simulation2D::BodyId, std::optional<Simulation2D::BodyId>> ContractSimulation2D::getJointBodies(JointId id) const {
    const Simulation2DClient::JointBodies joined = client.getJointBodies(id);
    if (joined.second == 0) {
        return {joined.first, std::nullopt};
    }

    return {joined.first, joined.second};
}

bool ContractSimulation2D::isJointEnabled(JointId id) const {
    return client.isJointEnabled(id);
}

void ContractSimulation2D::setJointEnabled(JointId id, bool value) {
    if (value) {
        client.enableJoint(id);
        return;
    }

    client.disableJoint(id);
}

void ContractSimulation2D::collectBodyJoints(BodyId id, std::vector<JointId>& joints) const {
    joints.clear();
    client.collectBodyJoints(id, ContractTypes2D::appendTo<Simulation2DClient::JointEntry>(joints));
}

float ContractSimulation2D::getJointValue(JointId id, JointValue which) const {
    return client.getJointValue(id, ContractTypes2D::toEnum<Simulation2DClient::JointValue>(which));
}

void ContractSimulation2D::setJointValue(JointId id, JointValue which, float value) {
    client.setJointValue(id, ContractTypes2D::toEnum<Simulation2DClient::JointValue>(which), value);
}

math::Vec2 ContractSimulation2D::getJointVector(JointId id, JointVector which) const {
    return client.getJointVector(id, ContractTypes2D::toEnum<Simulation2DClient::JointVector>(which));
}

void ContractSimulation2D::setJointVector(JointId id, JointVector which, math::Vec2 value) {
    client.setJointVector(id, ContractTypes2D::toEnum<Simulation2DClient::JointVector>(which), value);
}

Joint2D::Load ContractSimulation2D::getJointLoad(JointId id) const {
    return ContractTypes2D::fromContract(client.getJointLoad(id));
}

Joint2D::Spring ContractSimulation2D::getConstraintSpring(JointId id) const {
    return ContractTypes2D::fromContract(client.getConstraintSpring(id));
}

void ContractSimulation2D::setConstraintSpring(JointId id, const Joint2D::Spring& value) {
    client.setConstraintSpring(id, ContractTypes2D::toContract(value));
}

Joint2D::Spring ContractSimulation2D::getJointSpring(JointId id) const {
    return ContractTypes2D::fromContract(client.getJointSpring(id));
}

void ContractSimulation2D::setJointSpring(JointId id, const Joint2D::Spring& value) {
    client.setJointSpring(id, ContractTypes2D::toContract(value));
}

Joint2D::Motor ContractSimulation2D::getJointMotor(JointId id) const {
    return ContractTypes2D::fromContract(client.getJointMotor(id));
}

void ContractSimulation2D::setJointMotor(JointId id, const Joint2D::Motor& value) {
    client.setJointMotor(id, ContractTypes2D::toContract(value));
}

void ContractSimulation2D::setJointLimits(JointId id, float lower, float upper) {
    client.setJointLimits(id, lower, upper);
}

std::unique_ptr<CharacterMotion2D> ContractSimulation2D::createCharacter(BodyId body, const Character2D::Options& options) {
    require(capabilities.characters, Simulation2DClient::kWithoutCharacters);
    Simulation2DClient::CharacterOptions crossing = ContractTypes2D::toContract(options);
    crossing.shape = shapes.lend(options.shape);
    try {
        const CharacterMotion2DClient motion = core::ContractError::asInvalidArgument([this, body, &crossing] { return client.createCharacter(body, crossing); });
        return std::make_unique<ContractCharacterMotion2D>(motion, *this, shapes, crossing.shape, body, options.stepHeight);
    } catch (...) {
        shapes.endLoan(crossing.shape);
        throw;
    }
}

void ContractSimulation2D::keepBodyShape(BodyId id, std::shared_ptr<const CollisionShape2D> shape) {
    bodies.at(id).shape.shape = std::move(shape);
}

std::optional<Simulation2D::Hit> ContractSimulation2D::castRay(const math::Ray2D& ray, Collect collect, const QueryFilter& filter) const {
    require(capabilities.rayQueries, Simulation2DClient::kWithoutRayQueries);
    const Simulation2DClient::Hit hit = client.castRay(ContractTypes2D::toContract(ray), ContractTypes2D::toEnum<Simulation2DClient::Collect>(collect), ContractTypes2D::toContract(filter));
    if (!hit.found) {
        return std::nullopt;
    }

    return ContractTypes2D::fromContract(hit);
}

void ContractSimulation2D::castRayAll(const math::Ray2D& ray, const QueryFilter& filter, std::vector<Hit>& hits) const {
    require(capabilities.rayQueries, Simulation2DClient::kWithoutRayQueries);
    hits.clear();
    client.castRayAll(ContractTypes2D::toContract(ray), ContractTypes2D::toContract(filter), ContractTypes2D::appendTo<Simulation2DClient::Hit>(hits));
}

std::optional<Simulation2D::Hit> ContractSimulation2D::castShape(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, Collect collect, const QueryFilter& filter) const {
    require(capabilities.shapeQueries, Simulation2DClient::kWithoutShapeQueries);
    const Shapes2DService::Loan loan(shapes, shape);
    const Simulation2DClient::ShapeCast cast{.shape = loan.getHandle(), .start = ContractTypes2D::toContract(start), .motion = motion};
    const Simulation2DClient::Hit hit = client.castShape(cast, ContractTypes2D::toEnum<Simulation2DClient::Collect>(collect), ContractTypes2D::toContract(filter));
    if (!hit.found) {
        return std::nullopt;
    }

    return ContractTypes2D::fromContract(hit);
}

void ContractSimulation2D::castShapeAll(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const QueryFilter& filter, std::vector<Hit>& hits) const {
    require(capabilities.shapeQueries, Simulation2DClient::kWithoutShapeQueries);
    hits.clear();
    const Shapes2DService::Loan loan(shapes, shape);
    const Simulation2DClient::ShapeCast cast{.shape = loan.getHandle(), .start = ContractTypes2D::toContract(start), .motion = motion};
    client.castShapeAll(cast, ContractTypes2D::toContract(filter), ContractTypes2D::appendTo<Simulation2DClient::Hit>(hits));
}

void ContractSimulation2D::overlapShape(const CollisionShape2D& shape, const Body2D::Transform& transform, const QueryFilter& filter, std::vector<BodyId>& found) const {
    require(capabilities.shapeQueries, Simulation2DClient::kWithoutShapeQueries);
    found.clear();
    const Shapes2DService::Loan loan(shapes, shape);
    client.overlapShape(loan.getHandle(), ContractTypes2D::toContract(transform), ContractTypes2D::toContract(filter), ContractTypes2D::appendTo<Simulation2DClient::BodyEntry>(found));
}

void ContractSimulation2D::queryPoint(math::Vec2 point, const QueryFilter& filter, std::vector<BodyId>& found) const {
    require(capabilities.shapeQueries, Simulation2DClient::kWithoutShapeQueries);
    found.clear();
    client.queryPoint(point, ContractTypes2D::toContract(filter), ContractTypes2D::appendTo<Simulation2DClient::BodyEntry>(found));
}

void ContractSimulation2D::queryCircle(const math::Circle2D& circle, const QueryFilter& filter, std::vector<BodyId>& found) const {
    require(capabilities.shapeQueries, Simulation2DClient::kWithoutShapeQueries);
    found.clear();
    client.queryCircle({.center = circle.center, .radius = circle.radius}, ContractTypes2D::toContract(filter), ContractTypes2D::appendTo<Simulation2DClient::BodyEntry>(found));
}

void ContractSimulation2D::queryRect(const math::Rect2D& rect, const QueryFilter& filter, std::vector<BodyId>& found) const {
    require(capabilities.shapeQueries, Simulation2DClient::kWithoutShapeQueries);
    found.clear();
    client.queryRect(rect, ContractTypes2D::toContract(filter), ContractTypes2D::appendTo<Simulation2DClient::BodyEntry>(found));
}

void ContractSimulation2D::pick(math::Vec2 point, float radius, const QueryFilter& filter, std::vector<BodyId>& found) const {
    require(capabilities.shapeQueries, Simulation2DClient::kWithoutShapeQueries);
    found.clear();
    client.pick(point, radius, ContractTypes2D::toContract(filter), ContractTypes2D::appendTo<Simulation2DClient::BodyEntry>(found));
}

void ContractSimulation2D::findBodies(math::Vec2 center, float reach, std::uint32_t mask, BodyId self, std::vector<Nearby>& found) const {
    require(capabilities.shapeQueries, Simulation2DClient::kWithoutShapeQueries);
    found.clear();
    client.findBodies({.center = center, .reach = reach, .mask = mask, .searcher = self}, ContractTypes2D::appendTo<Simulation2DClient::Nearby>(found));
}

std::optional<Simulation2D::BodyId> ContractSimulation2D::castLine(math::Vec2 from, math::Vec2 to, std::uint32_t mask, BodyId skipped, BodyId alsoSkipped) const {
    require(capabilities.rayQueries, Simulation2DClient::kWithoutRayQueries);
    const HaylenHandle body = client.castLine({.from = from, .to = to, .mask = mask, .skipped = skipped, .alsoSkipped = alsoSkipped});
    if (body == 0) {
        return std::nullopt;
    }

    return body;
}

std::uint32_t ContractSimulation2D::getBodyCategory(BodyId id) const {
    return client.getBodyCategory(id);
}

} // namespace haylen::physics2d
