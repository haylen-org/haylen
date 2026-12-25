#include "2d/physics/LentSimulation2D.hpp"

#include <array>
#include <optional>
#include <utility>

#include "2d/physics/ContractContactFilter2D.hpp"
#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/LentCharacterMotion2D.hpp"
#include "2d/physics/Shapes2DService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/SinkList.hpp"

namespace haylen::physics2d {

LentSimulation2D::LentSimulation2D(std::unique_ptr<Simulation2D> lent, Shapes2DService& lender) noexcept : Simulation2DProvider(this), simulation(std::move(lent)), shapes(lender) {}

LentSimulation2D::~LentSimulation2D() = default;

// The receiver owns the lent object from here on and ends it with `release`.
Simulation2DClient LentSimulation2D::lend(std::unique_ptr<Simulation2D> simulation, Shapes2DService& shapes) {
    auto* lent = new LentSimulation2D(std::move(simulation), shapes);
    return lent->getClient();
}

void LentSimulation2D::step(float deltaSeconds) noexcept {
    simulation->step(deltaSeconds);
}

void LentSimulation2D::readEvents(Simulation2DClient::Event kind, HaylenSink sink) noexcept {
    simulation->readEvents(ContractTypes2D::toEnum<Simulation2D::Event>(kind), contacts);
    writeContacts(sink);
}

void LentSimulation2D::readJointBreaks(HaylenSink sink) noexcept {
    for (const Simulation2D::Break& broken : simulation->getJointBreaks()) {
        ContractTypes2D::write(sink, ContractTypes2D::toContract(broken));
    }
}

void LentSimulation2D::readMoves(HaylenSink sink) noexcept {
    simulation->readMoves(moves);
    core::SinkList::write(moves, [sink](const Simulation2D::Move& move) { ContractTypes2D::write(sink, ContractTypes2D::toContract(move)); });
}

// The simulation takes the new handler before the one it had ends.
void LentSimulation2D::setContactFilter(ContactFilter2DClient value) noexcept {
    if (!value.isPresent()) {
        simulation->setContactHandler(nullptr);
        contactFilter.reset();
        return;
    }

    auto handler = std::make_unique<ContractContactFilter2D>(value);
    simulation->setContactHandler(handler.get());
    contactFilter = std::move(handler);
}

void LentSimulation2D::configure(const Simulation2DClient::Settings& options) {
    simulation->configure(ContractTypes2D::fromContract(options));
}

Simulation2DClient::Settings LentSimulation2D::getSettings() noexcept {
    return ContractTypes2D::toContract(simulation->getSettings());
}

void LentSimulation2D::wakeAll() noexcept {
    simulation->wakeAll();
}

Simulation2DClient::Stats LentSimulation2D::getStats() noexcept {
    return ContractTypes2D::toContract(simulation->getStats());
}

std::uint64_t LentSimulation2D::getActiveBodyCount() noexcept {
    return simulation->getActiveBodyCount();
}

void LentSimulation2D::drawDebug(debug::DebugDrawClient target) noexcept {
    simulation->drawDebug(target);
}

std::uint64_t LentSimulation2D::computeStateHash() noexcept {
    return simulation->computeStateHash();
}

void LentSimulation2D::saveState(HaylenSink sink) noexcept {
    saved.clear();
    simulation->saveState(saved);
    ContractTypes2D::writeBytes(sink, saved);
}

bool LentSimulation2D::restoreState(std::span<const std::byte> state) noexcept {
    return simulation->restoreState(state);
}

std::uint64_t LentSimulation2D::computeLayoutHash() noexcept {
    return simulation->computeLayoutHash();
}

HaylenHandle LentSimulation2D::addBody(const Simulation2DClient::BodyOptions& options) {
    Body2D::Options received = ContractTypes2D::fromContract(options);
    received.shape = shapes.find(options.shape);
    return core::ContractError::asInvalidResult([this, &received] { return simulation->addBody(received); });
}

void LentSimulation2D::destroyBody(HaylenHandle body) noexcept {
    simulation->destroyBody(body);
}

bool LentSimulation2D::isBodyValid(HaylenHandle body) noexcept {
    return simulation->isBodyValid(body);
}

std::uint64_t LentSimulation2D::getBodySlot(HaylenHandle body) noexcept {
    return simulation->getBodySlot(body);
}

Simulation2DClient::BodyType LentSimulation2D::getBodyType(HaylenHandle body) noexcept {
    return ContractTypes2D::toEnum<Simulation2DClient::BodyType>(simulation->getBodyType(body));
}

void LentSimulation2D::setBodyType(HaylenHandle body, Simulation2DClient::BodyType value) noexcept {
    simulation->setBodyType(body, ContractTypes2D::toEnum<Body2D::Type>(value));
}

Simulation2DClient::BodyTransform LentSimulation2D::getBodyTransform(HaylenHandle body) noexcept {
    return ContractTypes2D::toContract(simulation->getBodyTransform(body));
}

void LentSimulation2D::setBodyTransform(HaylenHandle body, const Simulation2DClient::BodyTransform& value) {
    simulation->setBodyTransform(body, ContractTypes2D::fromContract(value));
}

void LentSimulation2D::moveBody(HaylenHandle body, const Simulation2DClient::BodyTransform& target, float seconds) {
    simulation->moveBody(body, ContractTypes2D::fromContract(target), seconds);
}

math::Vec2 LentSimulation2D::getBodyVector(HaylenHandle body, Simulation2DClient::BodyVector which) noexcept {
    return simulation->getBodyVector(body, ContractTypes2D::toEnum<Simulation2D::BodyVector>(which));
}

void LentSimulation2D::setBodyLinearVelocity(HaylenHandle body, math::Vec2 value) noexcept {
    simulation->setBodyLinearVelocity(body, value);
}

float LentSimulation2D::getBodyValue(HaylenHandle body, Simulation2DClient::BodyValue which) noexcept {
    return simulation->getBodyValue(body, ContractTypes2D::toEnum<Simulation2D::BodyValue>(which));
}

void LentSimulation2D::setBodyValue(HaylenHandle body, Simulation2DClient::BodyValue which, float value) noexcept {
    simulation->setBodyValue(body, ContractTypes2D::toEnum<Simulation2D::BodyValue>(which), value);
}

bool LentSimulation2D::hasBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) noexcept {
    return simulation->hasBodyFlag(body, ContractTypes2D::toEnum<Simulation2D::BodyFlag>(which));
}

void LentSimulation2D::enableBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) noexcept {
    simulation->setBodyFlag(body, ContractTypes2D::toEnum<Simulation2D::BodyFlag>(which), true);
}

void LentSimulation2D::disableBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) noexcept {
    simulation->setBodyFlag(body, ContractTypes2D::toEnum<Simulation2D::BodyFlag>(which), false);
}

bool LentSimulation2D::hasFastRotation(HaylenHandle body) noexcept {
    return simulation->hasFastRotation(body);
}

Simulation2DClient::MotionLocks LentSimulation2D::getMotionLocks(HaylenHandle body) noexcept {
    return ContractTypes2D::toContract(simulation->getMotionLocks(body));
}

void LentSimulation2D::setMotionLocks(HaylenHandle body, const Simulation2DClient::MotionLocks& value) {
    simulation->setMotionLocks(body, ContractTypes2D::fromContract(value));
}

Simulation2DClient::MassData LentSimulation2D::getMassData(HaylenHandle body) noexcept {
    return ContractTypes2D::toContract(simulation->getMassData(body));
}

void LentSimulation2D::setMassData(HaylenHandle body, const Simulation2DClient::MassData& value) {
    simulation->setMassData(body, ContractTypes2D::fromContract(value));
}

void LentSimulation2D::resetMass(HaylenHandle body) noexcept {
    simulation->resetMass(body);
}

math::Vec2 LentSimulation2D::getVelocityAt(HaylenHandle body, math::Vec2 point) noexcept {
    return simulation->getVelocityAt(body, point);
}

void LentSimulation2D::pushBody(HaylenHandle body, const Simulation2DClient::Push& push) {
    const std::optional<math::Vec2> point = push.hasPoint ? std::optional<math::Vec2>(push.point) : std::nullopt;
    simulation->pushBody(body, ContractTypes2D::toEnum<Simulation2D::Push>(push.kind), push.value, point, push.wake);
}

void LentSimulation2D::turnBody(HaylenHandle body, const Simulation2DClient::Turn& turn) {
    simulation->turnBody(body, ContractTypes2D::toEnum<Simulation2D::Push>(turn.kind), turn.value, turn.wake);
}

void LentSimulation2D::setDroppingThrough(HaylenHandle body, float seconds) noexcept {
    simulation->setDroppingThrough(body, seconds);
}

bool LentSimulation2D::isDroppingThrough(HaylenHandle body) noexcept {
    return simulation->isDroppingThrough(body);
}

void LentSimulation2D::setBodyShape(HaylenHandle body, const Simulation2DClient::BodyShape& shape) {
    Simulation2D::BodyShape received = ContractTypes2D::fromContract(shape);
    received.shape = shapes.find(shape.shape);
    core::ContractError::asInvalidResult([this, body, &received] { simulation->setBodyShape(body, received); });
}

void LentSimulation2D::addChild(HaylenHandle body, HaylenHandle compound) {
    const std::shared_ptr<const CollisionShape2D> received = shapes.find(compound);
    core::ContractError::asInvalidResult([this, body, &received] { simulation->addChild(body, received); });
}

void LentSimulation2D::removeChild(HaylenHandle body, HaylenHandle compound, std::uint32_t index) noexcept {
    simulation->removeChild(body, shapes.find(compound), index);
}

void LentSimulation2D::collectOverlaps(HaylenHandle body, HaylenSink sink) noexcept {
    simulation->collectOverlaps(body, bodies);
    writeBodies(sink);
}

math::Rect2D LentSimulation2D::getBodyBounds(HaylenHandle body) noexcept {
    return simulation->getBodyBounds(body);
}

void LentSimulation2D::readBodyContacts(HaylenHandle body, HaylenSink sink) noexcept {
    simulation->readBodyContacts(body, contacts);
    writeContacts(sink);
}

bool LentSimulation2D::isTouching(HaylenHandle body) noexcept {
    return simulation->isTouching(body);
}

void LentSimulation2D::readBodyOutlines(HaylenHandle body, HaylenSink sink) noexcept {
    for (const Body2D::Outline& outline : simulation->getBodyOutlines(body)) {
        ContractTypes2D::write(sink, ContractTypes2D::toContract(outline, outlinePoints));
    }
}

void LentSimulation2D::readParts(HaylenHandle body, Simulation2DClient::Space space, HaylenSink sink) noexcept {
    simulation->readParts(body, ContractTypes2D::toEnum<Simulation2D::Space>(space), parts);
    writeParts(sink);
}

void LentSimulation2D::overlapParts(math::Rect2D area, Simulation2DClient::Space space, HaylenSink sink) noexcept {
    simulation->overlapParts(area, ContractTypes2D::toEnum<Simulation2D::Space>(space), parts);
    writeParts(sink);
}

void LentSimulation2D::applyWind(HaylenHandle part, const Simulation2DClient::Wind& wind) {
    simulation->applyWind(part, wind.wind, wind.drag, wind.lift, wind.wake);
}

Simulation2DClient::ClosestPoint LentSimulation2D::getClosestPoint(HaylenHandle body, math::Vec2 point) noexcept {
    const std::optional<math::Vec2> closest = simulation->getClosestPoint(body, point);
    return {.found = closest.has_value(), .point = closest.value_or(math::Vec2{})};
}

// A polygon of more corners than a part holds is no part at all.
bool LentSimulation2D::isSolidPolygon(std::span<const HaylenVec2> points) noexcept {
    if (points.size() > Simulation2D::kMaxPolygonPoints) {
        return false;
    }

    std::array<math::Vec2, Simulation2D::kMaxPolygonPoints> corners{};
    for (std::size_t index = 0; index < points.size(); ++index) {
        corners[index] = core::ContractValues::fromC(points[index]);
    }

    return simulation->isSolidPolygon(std::span(corners.data(), points.size()));
}

math::Vec2 LentSimulation2D::toWorldPoint(HaylenHandle body, math::Vec2 local) noexcept {
    return simulation->toWorldPoint(body, local);
}

math::Vec2 LentSimulation2D::toLocalPoint(HaylenHandle body, math::Vec2 point) noexcept {
    return simulation->toLocalPoint(body, point);
}

math::Vec2 LentSimulation2D::toWorldVector(HaylenHandle body, math::Vec2 local) noexcept {
    return simulation->toWorldVector(body, local);
}

HaylenHandle LentSimulation2D::addJoint(const Simulation2DClient::JointOptions& options) {
    const Joint2D::Options received = ContractTypes2D::fromContract(options);
    const std::optional<Simulation2D::BodyId> second = options.second == 0 ? std::nullopt : std::optional<Simulation2D::BodyId>(options.second);
    const Joint2D::Type type = ContractTypes2D::toEnum<Joint2D::Type>(options.type);
    return core::ContractError::asInvalidResult([this, type, &options, second, &received] { return simulation->addJoint(type, options.first, second, received); });
}

void LentSimulation2D::destroyJoint(HaylenHandle joint) noexcept {
    simulation->destroyJoint(joint);
}

bool LentSimulation2D::isJointValid(HaylenHandle joint) noexcept {
    return simulation->isJointValid(joint);
}

Simulation2DClient::JointType LentSimulation2D::getJointType(HaylenHandle joint) noexcept {
    return ContractTypes2D::toEnum<Simulation2DClient::JointType>(simulation->getJointType(joint));
}

Simulation2DClient::JointBodies LentSimulation2D::getJointBodies(HaylenHandle joint) noexcept {
    const auto [first, second] = simulation->getJointBodies(joint);
    return {.first = first, .second = second.value_or(0)};
}

bool LentSimulation2D::isJointEnabled(HaylenHandle joint) noexcept {
    return simulation->isJointEnabled(joint);
}

void LentSimulation2D::enableJoint(HaylenHandle joint) noexcept {
    simulation->setJointEnabled(joint, true);
}

void LentSimulation2D::disableJoint(HaylenHandle joint) noexcept {
    simulation->setJointEnabled(joint, false);
}

void LentSimulation2D::collectBodyJoints(HaylenHandle body, HaylenSink sink) noexcept {
    simulation->collectBodyJoints(body, joints);
    core::SinkList::write(joints, [sink](Simulation2D::JointId joint) { ContractTypes2D::write(sink, Simulation2DClient::JointEntry{.joint = joint}); });
}

float LentSimulation2D::getJointValue(HaylenHandle joint, Simulation2DClient::JointValue which) noexcept {
    return simulation->getJointValue(joint, ContractTypes2D::toEnum<Simulation2D::JointValue>(which));
}

void LentSimulation2D::setJointValue(HaylenHandle joint, Simulation2DClient::JointValue which, float value) noexcept {
    simulation->setJointValue(joint, ContractTypes2D::toEnum<Simulation2D::JointValue>(which), value);
}

math::Vec2 LentSimulation2D::getJointVector(HaylenHandle joint, Simulation2DClient::JointVector which) noexcept {
    return simulation->getJointVector(joint, ContractTypes2D::toEnum<Simulation2D::JointVector>(which));
}

void LentSimulation2D::setJointVector(HaylenHandle joint, Simulation2DClient::JointVector which, math::Vec2 value) noexcept {
    simulation->setJointVector(joint, ContractTypes2D::toEnum<Simulation2D::JointVector>(which), value);
}

Simulation2DClient::Load LentSimulation2D::getJointLoad(HaylenHandle joint) noexcept {
    return ContractTypes2D::toContract(simulation->getJointLoad(joint));
}

Simulation2DClient::Spring LentSimulation2D::getConstraintSpring(HaylenHandle joint) noexcept {
    return ContractTypes2D::toContract(simulation->getConstraintSpring(joint));
}

void LentSimulation2D::setConstraintSpring(HaylenHandle joint, const Simulation2DClient::Spring& value) {
    simulation->setConstraintSpring(joint, ContractTypes2D::fromContract(value));
}

Simulation2DClient::Spring LentSimulation2D::getJointSpring(HaylenHandle joint) noexcept {
    return ContractTypes2D::toContract(simulation->getJointSpring(joint));
}

void LentSimulation2D::setJointSpring(HaylenHandle joint, const Simulation2DClient::Spring& value) {
    simulation->setJointSpring(joint, ContractTypes2D::fromContract(value));
}

Simulation2DClient::Motor LentSimulation2D::getJointMotor(HaylenHandle joint) noexcept {
    return ContractTypes2D::toContract(simulation->getJointMotor(joint));
}

void LentSimulation2D::setJointMotor(HaylenHandle joint, const Simulation2DClient::Motor& value) {
    simulation->setJointMotor(joint, ContractTypes2D::fromContract(value));
}

void LentSimulation2D::setJointLimits(HaylenHandle joint, float lower, float upper) noexcept {
    simulation->setJointLimits(joint, lower, upper);
}

CharacterMotion2DClient LentSimulation2D::createCharacter(HaylenHandle body, const Simulation2DClient::CharacterOptions& options) {
    Character2D::Options received = ContractTypes2D::fromContract(options);
    received.shape = shapes.find(options.shape);
    std::unique_ptr<CharacterMotion2D> motion = core::ContractError::asInvalidResult([this, body, &received] { return simulation->createCharacter(body, received); });
    return LentCharacterMotion2D::lend(std::move(motion), shapes);
}

Simulation2DClient::Hit LentSimulation2D::castRay(const Simulation2DClient::Ray& ray, Simulation2DClient::Collect collect, const Simulation2DClient::QueryFilter& filter) {
    const std::optional<Simulation2D::Hit> hit = simulation->castRay(ContractTypes2D::fromContract(ray), ContractTypes2D::toEnum<Simulation2D::Collect>(collect), ContractTypes2D::fromContract(filter));
    return hit ? ContractTypes2D::toContract(*hit) : Simulation2DClient::Hit{};
}

// The threads of a batch of rays cast side by side, so each thread keeps the hits of its casts, which its next cast reuses.
void LentSimulation2D::castRayAll(const Simulation2DClient::Ray& ray, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) {
    thread_local std::vector<Simulation2D::Hit> found;
    simulation->castRayAll(ContractTypes2D::fromContract(ray), ContractTypes2D::fromContract(filter), found);
    writeHits(sink, found);
}

Simulation2DClient::Hit LentSimulation2D::castShape(const Simulation2DClient::ShapeCast& cast, Simulation2DClient::Collect collect, const Simulation2DClient::QueryFilter& filter) {
    const std::shared_ptr<const CollisionShape2D> shape = shapes.find(cast.shape);
    const std::optional<Simulation2D::Hit> hit = simulation->castShape(*shape, ContractTypes2D::fromContract(cast.start), cast.motion, ContractTypes2D::toEnum<Simulation2D::Collect>(collect), ContractTypes2D::fromContract(filter));
    return hit ? ContractTypes2D::toContract(*hit) : Simulation2DClient::Hit{};
}

void LentSimulation2D::castShapeAll(const Simulation2DClient::ShapeCast& cast, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) {
    const std::shared_ptr<const CollisionShape2D> shape = shapes.find(cast.shape);
    simulation->castShapeAll(*shape, ContractTypes2D::fromContract(cast.start), cast.motion, ContractTypes2D::fromContract(filter), hits);
    writeHits(sink, hits);
}

void LentSimulation2D::overlapShape(HaylenHandle shape, const Simulation2DClient::BodyTransform& transform, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) {
    const std::shared_ptr<const CollisionShape2D> received = shapes.find(shape);
    simulation->overlapShape(*received, ContractTypes2D::fromContract(transform), ContractTypes2D::fromContract(filter), bodies);
    writeBodies(sink);
}

void LentSimulation2D::queryPoint(math::Vec2 point, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) {
    simulation->queryPoint(point, ContractTypes2D::fromContract(filter), bodies);
    writeBodies(sink);
}

void LentSimulation2D::queryCircle(const Simulation2DClient::Circle& circle, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) {
    simulation->queryCircle({.center = circle.center, .radius = circle.radius}, ContractTypes2D::fromContract(filter), bodies);
    writeBodies(sink);
}

void LentSimulation2D::queryRect(math::Rect2D area, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) {
    simulation->queryRect(area, ContractTypes2D::fromContract(filter), bodies);
    writeBodies(sink);
}

void LentSimulation2D::pick(math::Vec2 point, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) {
    simulation->pick(point, radius, ContractTypes2D::fromContract(filter), bodies);
    writeBodies(sink);
}

// The threads of the senses search side by side, so each thread keeps the bodies of its searches, which its next search reuses.
void LentSimulation2D::findBodies(const Simulation2DClient::Search& search, HaylenSink sink) {
    thread_local std::vector<Simulation2D::Nearby> found;
    simulation->findBodies(search.center, search.reach, search.mask, search.searcher, found);
    core::SinkList::write(found, [sink](const Simulation2D::Nearby& nearby) { ContractTypes2D::write(sink, ContractTypes2D::toContract(nearby)); });
}

HaylenHandle LentSimulation2D::castLine(const Simulation2DClient::Line& line) {
    return simulation->castLine(line.from, line.to, line.mask, line.skipped, line.alsoSkipped).value_or(0);
}

std::uint32_t LentSimulation2D::getBodyCategory(HaylenHandle body) noexcept {
    return simulation->getBodyCategory(body);
}

void LentSimulation2D::release() noexcept {
    delete this;
}

void LentSimulation2D::writeContacts(HaylenSink sink) {
    // clang-format off
    core::SinkList::write(contacts, [sink](const Simulation2D::Contact& contact) {
        ContractTypes2D::ContactPoints points{};
        ContractTypes2D::write(sink, ContractTypes2D::toContract(contact, points));
    });
    // clang-format on
}

void LentSimulation2D::writeBodies(HaylenSink sink) {
    core::SinkList::write(bodies, [sink](Simulation2D::BodyId body) { ContractTypes2D::write(sink, Simulation2DClient::BodyEntry{.body = body}); });
}

void LentSimulation2D::writeParts(HaylenSink sink) {
    // clang-format off
    core::SinkList::write(parts, [sink](const Simulation2D::Part& part) {
        ContractTypes2D::PartPoints points{};
        ContractTypes2D::PartPoints normals{};
        ContractTypes2D::write(sink, ContractTypes2D::toContract(part, points, normals));
    });
    // clang-format on
}

void LentSimulation2D::writeHits(HaylenSink sink, std::vector<Simulation2D::Hit>& found) {
    core::SinkList::write(found, [sink](const Simulation2D::Hit& hit) { ContractTypes2D::write(sink, ContractTypes2D::toContract(hit)); });
}

} // namespace haylen::physics2d
