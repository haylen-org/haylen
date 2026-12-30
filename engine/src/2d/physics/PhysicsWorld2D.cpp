#include "haylen/2d/physics/PhysicsWorld2D.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/physics/JointValidator2D.hpp"
#include "2d/physics/ValueValidator2D.hpp"
#include "2d/physics/WorldQueries2D.hpp"
#include "2d/physics/WorldSlots2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/physics/StateBytes.hpp"
#include "haylen/port/Contract.hpp"
#include "physics/BatchReads.hpp"
#include "physics/StepScope.hpp"

namespace haylen::physics2d {

debug::ObjectCounter& PhysicsWorld2D::bodyCounter = *new debug::ObjectCounter("PhysicsBody2D", debug::ObjectCounter::Kind::Native);
debug::ObjectCounter& PhysicsWorld2D::contactCounter = *new debug::ObjectCounter("PhysicsContact2D", debug::ObjectCounter::Kind::Native);

// The rules decide before the listeners, so a listener never hears a pair that the rules keep apart.
bool PhysicsWorld2D::ListenerBridge::validate(Simulation2D::BodyId first, Simulation2D::BodyId second) {
    const Simulation2D& simulated = world.getSimulation();
    if (world.contactRules.ignores(simulated.getBodyShape(first).filter, simulated.getBodyShape(second).filter)) {
        return false;
    }

    const Body2D firstBody = world.toBody(first);
    const Body2D secondBody = world.toBody(second);
    return std::ranges::all_of(world.listeners, [&](ContactListener2D* listener) { return listener->validate(firstBody, secondBody); });
}

void PhysicsWorld2D::ListenerBridge::adjust(const Simulation2D::Contact& contact, ContactListener2D::Settings& material) {
    const Simulation2D& simulated = world.getSimulation();
    world.contactRules.adjust(simulated.getBodyShape(contact.first).filter, simulated.getBodyShape(contact.second).filter, material);
    if (world.listeners.empty()) {
        return;
    }

    const ContactEvent2D event = world.toContactEvent(contact);
    for (ContactListener2D* listener : world.listeners) {
        listener->adjust(event, material);
    }
}

std::shared_ptr<Backend2D> PhysicsWorld2D::requireBackend(std::shared_ptr<Backend2D> source) {
    if (source == nullptr) {
        throw std::invalid_argument("A 2D physics world needs the backend that simulates it.");
    }

    return source;
}

// The slot of the world comes last, once the backend made the simulation, so a world that fails to start holds none.
PhysicsWorld2D::PhysicsWorld2D(const WorldSettings2D& initial, std::shared_ptr<Backend2D> source, core::JobSystem* jobSystem) : settings(initial), backend(requireBackend(std::move(source))), capabilities(backend->getCapabilities()), jobs(jobSystem), queries(std::make_unique<WorldQueries2D>(*this)) {
    checkValues(settings);
    if (!(settings.pixelsPerMeter > 0.0F) || !std::isfinite(settings.pixelsPerMeter) || settings.subSteps < 1 || settings.subSteps > kMaxSubSteps || settings.threads < 1) {
        throw std::invalid_argument("A physics world needs positive pixels per meter, from 1 to " + std::to_string(kMaxSubSteps) + " sub-steps and at least one thread.");
    }

    if (settings.threads > 1 && jobSystem == nullptr) {
        throw std::invalid_argument("A physics world with more than one thread needs a job system.");
    }

    // A platform without threads besides the one of the frames, such as a page, steps every world on that thread.
    settings.threads = port::Contract::hasThreads() ? std::min(settings.threads, kMaxThreads) : 1;
    simulation = backend->createSimulation(settings, jobSystem);
    if (jobSystem != nullptr) {
        reads = std::make_unique<physics::BatchReads<RayBatch2D>>(*jobSystem);
    }

    settings = simulation->getSettings();
    key = WorldSlots2D::acquire();
}

void PhysicsWorld2D::checkValues(const WorldSettings2D& value) {
    checkGravity(value.gravity);
    ValueValidator2D::checkPositive(value.contactSpring.frequency, kContactSpringMessage);
    ValueValidator2D::checkPositive(value.contactSpring.damping, kContactSpringMessage);
    for (const std::optional<float>& speed : {value.contactPushSpeed, value.maxLinearSpeed, value.restitutionThreshold, value.hitThreshold}) {
        ValueValidator2D::checkSpeed(speed.value_or(0.0F));
    }
}

math::Vec2 PhysicsWorld2D::checkGravity(math::Vec2 value) {
    return ValueValidator2D::checkFinite(value, "The gravity of a 2D physics world must be a vector of two finite numbers.");
}

PhysicsWorld2D::~PhysicsWorld2D() {
    destroy();
}

void PhysicsWorld2D::destroy() noexcept {
    if (isDestroyed() || ending) {
        return;
    }

    finishReads();
    ending = true;
    while (std::exchange(destroyHooksWait, false)) {
        destroyHooks.emit();
    }

    destroyHooks.clear();
    if (reads) {
        reads->end();
    }

    WorldSlots2D::release(key);
    key = 0;
    beforeHooks.clear();
    afterHooks.clear();
    events = {};
    jointBreaks.clear();
    destroyedBodies.clear();
    chainTies.clear();
    ragdolls.clear();
    motions.clear();
    listeners.clear();
    contactRules = {};
    simulation.reset();
    liveBodies.set(0);
    liveContacts.set(0);
}

const Simulation2D& PhysicsWorld2D::getSimulation() const {
    checkLive();
    return *simulation;
}

void PhysicsWorld2D::requireCapability(bool named, std::string_view lacks) const {
    if (!named) {
        core::ContractCapabilities::require(named, std::format("2D physics backend \"{}\"", getBackendName()), lacks);
    }
}

void PhysicsWorld2D::checkLive() const {
    if (isDestroyed()) {
        throw std::logic_error("The physics world was destroyed.");
    }
}

Simulation2D& PhysicsWorld2D::changeSimulation() {
    checkLive();
    finishReads();
    return *simulation;
}

void PhysicsWorld2D::finishReads() {
    if (reads) {
        reads->finish();
    }
}

void PhysicsWorld2D::configure(const WorldSettings2D& value) {
    Simulation2D& simulated = changeSimulation();
    settings = value;
    simulated.configure(settings);
}

Body2D PhysicsWorld2D::toBody(Simulation2D::BodyId id) const noexcept {
    return id == 0 ? Body2D{} : Body2D(const_cast<PhysicsWorld2D*>(this), id);
}

ContactEvent2D PhysicsWorld2D::toContactEvent(const Simulation2D::Contact& contact) const noexcept {
    return {.first = toBody(contact.first), .second = toBody(contact.second), .firstShape = contact.firstShape, .secondShape = contact.secondShape, .normal = contact.normal, .speed = contact.speed, .points = contact.points, .pointCount = contact.pointCount};
}

SensorEvent2D PhysicsWorld2D::toSensorEvent(const Simulation2D::Contact& contact) const noexcept {
    return {.sensor = toBody(contact.first), .visitor = toBody(contact.second), .sensorShape = contact.firstShape, .visitorShape = contact.secondShape};
}

Body2D PhysicsWorld2D::addBody(const Body2D::Options& options) {
    Simulation2D& simulated = changeSimulation();
    options.material.validate();
    ValueValidator2D::checkSensorChains(options.shape.get(), options.sensor);
    ValueValidator2D::checkTransform({.position = options.position, .rotation = options.rotation});
    ValueValidator2D::checkBody("linear velocity", options.linearVelocity);
    ValueValidator2D::checkBody("angular velocity", options.angularVelocity);
    ValueValidator2D::checkBody("gravity scale", options.gravityScale);
    ValueValidator2D::checkDamping(options.linearDamping);
    ValueValidator2D::checkDamping(options.angularDamping);
    ValueValidator2D::checkContinuousThreshold(options.continuousThreshold);
    if (options.sleepVelocity) {
        ValueValidator2D::checkSpeed(*options.sleepVelocity);
    }

    const Body2D body{this, simulated.addBody(options)};
    restartMotion(body.getId());
    numberBody(body.getId());
    countObjects();
    return body;
}

void PhysicsWorld2D::countObjects() {
    const WorldStats2D stats = simulation->getStats();
    liveBodies.set(static_cast<std::size_t>(stats.bodies));
    liveContacts.set(static_cast<std::size_t>(stats.contacts));
}

Joint2D PhysicsWorld2D::addJoint(Joint2D::Type type, const Body2D& first, const std::optional<Body2D>& second, const Joint2D::Options& options) {
    Simulation2D& simulated = changeSimulation();
    const bool firstLive = first.isValid() && first.getWorld() == this;
    const bool secondLive = !second || (second->isValid() && second->getWorld() == this && *second != first);
    if (!firstLive || !secondLive) {
        throw std::invalid_argument("A joint needs live bodies of this world, and two different ones when it has a second body.");
    }

    const Joint2D::Options checked = JointValidator2D::check(type, options, !second, getPixelsPerMeter());
    const std::optional<Simulation2D::BodyId> secondId = second ? std::optional(second->getId()) : std::nullopt;
    return {this, simulated.addJoint(type, first.getId(), secondId, checked)};
}

void PhysicsWorld2D::addContactListener(ContactListener2D& listener) {
    checkLive();
    if (std::ranges::find(listeners, &listener) != listeners.end()) {
        return;
    }

    requireCapability(capabilities.contactFilter, Simulation2DClient::kWithoutContactFilter);
    listeners.push_back(&listener);
    updateContactHandler();
}

void PhysicsWorld2D::removeContactListener(ContactListener2D& listener) {
    if (std::erase(listeners, &listener) > 0 && !isDestroyed()) {
        updateContactHandler();
    }
}

void PhysicsWorld2D::setContactRules(ContactRules2D value) {
    checkLive();
    value.validate();
    requireCapability(capabilities.contactFilter || value.empty(), Simulation2DClient::kWithoutContactFilter);
    contactRules = std::move(value);
    updateContactHandler();
    simulation->wakeAll();
}

void PhysicsWorld2D::updateContactHandler() {
    const bool needed = !listeners.empty() || !contactRules.empty();
    changeSimulation().setContactHandler(needed ? &bridge : nullptr);
}

void PhysicsWorld2D::addHelper(WorldHelper2D& helper) {
    if (std::ranges::find(helpers, &helper) == helpers.end()) {
        helpers.push_back(&helper);
    }
}

void PhysicsWorld2D::removeHelper(WorldHelper2D& helper) noexcept {
    std::erase(helpers, &helper);
}

core::Connection PhysicsWorld2D::addStepHook(StepPhase phase, StepHook hook, core::Lifetime owner) {
    checkLive();
    core::Signal<float>& hooks = phase == StepPhase::Before ? beforeHooks : afterHooks;
    return hooks.connect(std::move(hook), {.owner = std::move(owner)});
}

core::Connection PhysicsWorld2D::addDestroyHook(std::function<void()> hook, core::Lifetime owner) {
    checkLive();
    destroyHooksWait = true;
    return destroyHooks.connect(std::move(hook), {.once = true, .owner = std::move(owner)});
}

void PhysicsWorld2D::addRagdoll(const Ragdoll2D& ragdoll) {
    std::erase_if(ragdolls, [](const Ragdoll2D& known) { return !known.getBody(Ragdoll2D::kRootPart).isValid(); });
    ragdolls.push_back(ragdoll);
}

void PhysicsWorld2D::tieToChain(const Joint2D& joint, std::span<const Joint2D> chain) {
    ChainTie& tie = chainTies.emplace_back();
    tie.joint = joint.getId();
    for (const Joint2D& link : chain) {
        tie.chain.push_back(link.getId());
    }
}

// Removes the joints whose chains lost a link since the last step, so the pieces of a cut rope fall apart.
void PhysicsWorld2D::releaseBrokenChains() {
    Simulation2D& simulated = changeSimulation();
    // clang-format off
    std::erase_if(chainTies, [&simulated](const ChainTie& tie) {
        if (!simulated.isJointValid(tie.joint)) {
            return true;
        }

        if (std::ranges::all_of(tie.chain, [&simulated](std::uint64_t link) { return simulated.isJointValid(link); })) {
            return false;
        }

        simulated.removeJoint(tie.joint);
        return true;
    });
    // clang-format on
}

bool PhysicsWorld2D::isDroppingThrough(const Body2D& body) const {
    return getSimulation().isDroppingThrough(body.getId());
}

// A hook before the step may start a batch of queries, so the step finishes the reads after the hooks.
void PhysicsWorld2D::step(float deltaSeconds) {
    checkLive();
    ValueValidator2D::checkNotNegative(deltaSeconds, "A step of a 2D physics world takes a time of zero seconds or more.");
    releaseBrokenChains();
    const auto hooksStart = std::chrono::steady_clock::now();
    beforeHooks.emit(deltaSeconds);
    auto hooked = std::chrono::steady_clock::now() - hooksStart;

    // A hook that destroyed the world ends the step.
    if (isDestroyed()) {
        return;
    }

    lastStep = deltaSeconds;
    Simulation2D& simulated = changeSimulation();
    {
        const physics::StepScope scope(advancing);
        simulated.step(deltaSeconds);
    }

    events.contactsRead = false;
    events.sensorsRead = false;
    events.bodiesRead = false;
    collectJointBreaks();

    if (settings.interpolate) {
        recordMotion();
    }

    countObjects();

    const auto afterStart = std::chrono::steady_clock::now();
    afterHooks.emit(deltaSeconds);
    hooked += std::chrono::steady_clock::now() - afterStart;
    hookTime = std::chrono::duration<float>(hooked).count();
}

void PhysicsWorld2D::collectJointBreaks() {
    jointBreaks.clear();
    for (const Simulation2D::Break& broken : simulation->getJointBreaks()) {
        const std::optional<Body2D> second = broken.second ? std::optional(toBody(*broken.second)) : std::nullopt;
        jointBreaks.push_back({.joint = {this, broken.joint}, .first = toBody(broken.first), .second = second, .load = broken.load});
    }
}

// Every body that moved goes on from where the last step that moved it left it, or from where it was placed since then.
void PhysicsWorld2D::recordMotion() {
    ++motionStep;
    simulation->readMoves(moves);
    for (const Simulation2D::Move& move : moves) {
        Motion& motion = motions[simulation->getBodySlot(move.body)];
        motion.previous = motion.current;
        motion.current = move.transform;
        motion.step = motionStep;
    }
}

void PhysicsWorld2D::restartMotion(std::uint64_t id) {
    if (!settings.interpolate) {
        return;
    }

    const std::size_t slot = simulation->getBodySlot(id);
    if (slot >= motions.size()) {
        motions.resize(slot + 1);
    }

    const Body2D::Transform placed = simulation->getBodyTransform(id);
    motions[slot] = {.previous = placed, .current = placed};
}

Body2D::Transform PhysicsWorld2D::blendMotion(const Body2D& body, float blend) const {
    const Body2D::Transform actual = simulation->getBodyTransform(body.getId());
    const Motion& motion = motions[simulation->getBodySlot(body.getId())];
    if (motion.step != motionStep || motion.current.position != actual.position || motion.current.rotation != actual.rotation) {
        return actual;
    }

    const float turn = std::remainder(motion.current.rotation - motion.previous.rotation, math::Math::kTau);
    return {.position = math::Vec2::lerp(motion.previous.position, motion.current.position, blend), .rotation = motion.previous.rotation + turn * blend};
}

Body2D::Transform PhysicsWorld2D::getInterpolatedTransform(const Body2D& body, float blend) const {
    if (!settings.interpolate) {
        throw std::logic_error("Only a world created with interpolation blends the transforms of its bodies.");
    }

    if (body.getWorld() != this || !body.isValid()) {
        throw std::invalid_argument("Body transforms need live bodies of this world.");
    }

    return blendMotion(body, std::clamp(blend, 0.0F, 1.0F));
}

// A body that the app removed since the step is no longer listed.
void PhysicsWorld2D::collectAwakeBodies(std::vector<Body2D>& bodies) {
    bodies.clear();
    const Simulation2D& stepped = getSimulation();
    stepped.readMoves(moves);
    for (const Simulation2D::Move& move : moves) {
        if (stepped.isBodyValid(move.body)) {
            bodies.push_back(toBody(move.body));
        }
    }
}

void PhysicsWorld2D::readContacts(Simulation2D::Event kind, std::vector<ContactEvent2D>& target) const {
    simulation->readEvents(kind, events.read);
    target.clear();
    for (const Simulation2D::Contact& contact : events.read) {
        target.push_back(toContactEvent(contact));
    }
}

void PhysicsWorld2D::readContactEvents() const {
    if (events.contactsRead) {
        return;
    }

    checkLive();
    events.contactsRead = true;
    readContacts(Simulation2D::Event::ContactBegin, events.contactBegins);
    readContacts(Simulation2D::Event::ContactPersist, events.contactPersists);
    readContacts(Simulation2D::Event::ContactEnd, events.contactEnds);
    readContacts(Simulation2D::Event::ContactHit, events.contactHits);
}

void PhysicsWorld2D::readSensors(Simulation2D::Event kind, std::vector<SensorEvent2D>& target) const {
    simulation->readEvents(kind, events.read);
    target.clear();
    for (const Simulation2D::Contact& contact : events.read) {
        target.push_back(toSensorEvent(contact));
    }
}

void PhysicsWorld2D::readSensorEvents() const {
    if (events.sensorsRead) {
        return;
    }

    checkLive();
    events.sensorsRead = true;
    readSensors(Simulation2D::Event::SensorBegin, events.sensorBegins);
    readSensors(Simulation2D::Event::SensorEnd, events.sensorEnds);
}

void PhysicsWorld2D::readBodies(Simulation2D::Event kind, std::vector<Body2D>& target) const {
    simulation->readEvents(kind, events.read);
    target.clear();
    for (const Simulation2D::Contact& change : events.read) {
        target.push_back(toBody(change.first));
    }
}

void PhysicsWorld2D::readBodyEvents() const {
    if (events.bodiesRead) {
        return;
    }

    checkLive();
    events.bodiesRead = true;
    readBodies(Simulation2D::Event::BodyWake, events.wokenBodies);
    readBodies(Simulation2D::Event::BodySleep, events.sleepingBodies);
}

const std::vector<ContactEvent2D>& PhysicsWorld2D::getContactBegins() const {
    readContactEvents();
    return events.contactBegins;
}

const std::vector<ContactEvent2D>& PhysicsWorld2D::getContactPersists() const {
    readContactEvents();
    return events.contactPersists;
}

const std::vector<ContactEvent2D>& PhysicsWorld2D::getContactEnds() const {
    readContactEvents();
    return events.contactEnds;
}

const std::vector<ContactEvent2D>& PhysicsWorld2D::getContactHits() const {
    readContactEvents();
    return events.contactHits;
}

const std::vector<SensorEvent2D>& PhysicsWorld2D::getSensorBegins() const {
    readSensorEvents();
    return events.sensorBegins;
}

const std::vector<SensorEvent2D>& PhysicsWorld2D::getSensorEnds() const {
    readSensorEvents();
    return events.sensorEnds;
}

const std::vector<Body2D>& PhysicsWorld2D::getWokenBodies() const {
    readBodyEvents();
    return events.wokenBodies;
}

const std::vector<Body2D>& PhysicsWorld2D::getSleepingBodies() const {
    readBodyEvents();
    return events.sleepingBodies;
}

std::uint64_t PhysicsWorld2D::getBodySerial(const Body2D& body) const {
    if (body.getWorld() != this || !body.isValid()) {
        throw std::invalid_argument("The serial of a body needs a live body of this world.");
    }

    return bodySerials[simulation->getBodySlot(body.getId())];
}

void PhysicsWorld2D::numberBody(std::uint64_t id) {
    const std::size_t slot = simulation->getBodySlot(id);
    if (slot >= bodySerials.size()) {
        bodySerials.resize(slot + 1);
    }

    bodySerials[slot] = ++lastSerial;
}

void PhysicsWorld2D::takeDestroyedBodies(std::vector<std::uint64_t>& ids) {
    ids.insert(ids.end(), destroyedBodies.begin(), destroyedBodies.end());
    destroyedBodies.clear();
}

void PhysicsWorld2D::forgetBody(std::uint64_t id) {
    destroyedBodies.push_back(id);
}

void PhysicsWorld2D::checkTransforms(std::span<const Body2D> bodies, std::size_t valueCount) const {
    if (valueCount < bodies.size() * 3) {
        throw std::invalid_argument("Body transforms take three floats for each body.");
    }

    for (const Body2D& body : bodies) {
        if (body.getWorld() != this || !body.isValid()) {
            throw std::invalid_argument("Body transforms need live bodies of this world.");
        }
    }
}

void PhysicsWorld2D::readTransforms(std::span<const Body2D> bodies, std::span<float> values, std::optional<float> blend) const {
    checkTransforms(bodies, values.size());
    if (blend && !settings.interpolate) {
        throw std::logic_error("Only a world created with interpolation blends the transforms of its bodies.");
    }

    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const Body2D::Transform transform = blend ? blendMotion(bodies[index], std::clamp(*blend, 0.0F, 1.0F)) : simulation->getBodyTransform(bodies[index].getId());
        values[index * 3] = transform.position.x;
        values[index * 3 + 1] = transform.position.y;
        values[index * 3 + 2] = transform.rotation;
    }
}

void PhysicsWorld2D::writeTransforms(std::span<const Body2D> bodies, std::span<const float> values) {
    checkTransforms(bodies, values.size());
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        ValueValidator2D::checkTransform({.position = {values[index * 3], values[index * 3 + 1]}, .rotation = values[index * 3 + 2]});
    }

    Simulation2D& simulated = changeSimulation();
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        simulated.setBodyTransform(bodies[index].getId(), {.position = {values[index * 3], values[index * 3 + 1]}, .rotation = values[index * 3 + 2]});
        restartMotion(bodies[index].getId());
    }
}

void PhysicsWorld2D::setGravity(math::Vec2 value) {
    WorldSettings2D changed = settings;
    changed.gravity = checkGravity(value);
    configure(changed);
    simulation->wakeAll();
}

void PhysicsWorld2D::wakeAll() {
    changeSimulation().wakeAll();
}

void PhysicsWorld2D::setSubSteps(int value) {
    if (value < 1 || value > kMaxSubSteps) {
        throw std::invalid_argument("A physics world takes from 1 to " + std::to_string(kMaxSubSteps) + " sub-steps.");
    }

    WorldSettings2D changed = settings;
    changed.subSteps = value;
    configure(changed);
}

void PhysicsWorld2D::setContinuousEnabled(bool value) {
    WorldSettings2D changed = settings;
    changed.continuous = value;
    configure(changed);
}

void PhysicsWorld2D::setSleepEnabled(bool value) {
    WorldSettings2D changed = settings;
    changed.sleepEnabled = value;
    configure(changed);
}

void PhysicsWorld2D::setMaxLinearSpeed(float value) {
    WorldSettings2D changed = settings;
    changed.maxLinearSpeed = ValueValidator2D::checkSpeed(value);
    configure(changed);
}

void PhysicsWorld2D::setContactSpring(const Joint2D::Spring& value) {
    WorldSettings2D changed = settings;
    changed.contactSpring = {.frequency = ValueValidator2D::checkPositive(value.frequency, kContactSpringMessage), .damping = ValueValidator2D::checkPositive(value.damping, kContactSpringMessage)};
    configure(changed);
}

void PhysicsWorld2D::setContactPushSpeed(float value) {
    WorldSettings2D changed = settings;
    changed.contactPushSpeed = ValueValidator2D::checkSpeed(value);
    configure(changed);
}

void PhysicsWorld2D::setRestitutionThreshold(float value) {
    WorldSettings2D changed = settings;
    changed.restitutionThreshold = ValueValidator2D::checkSpeed(value);
    configure(changed);
}

void PhysicsWorld2D::setHitThreshold(float value) {
    WorldSettings2D changed = settings;
    changed.hitThreshold = ValueValidator2D::checkSpeed(value);
    configure(changed);
}

std::optional<RaycastHit2D> PhysicsWorld2D::raycast(const math::Ray2D& ray, const PhysicsQueryFilter2D& filter) {
    checkLive();
    return queries->castRay(ray, WorldQueries2D::Collect::Closest, filter, nullptr);
}

std::optional<RaycastHit2D> PhysicsWorld2D::raycastAny(const math::Ray2D& ray, const PhysicsQueryFilter2D& filter) {
    checkLive();
    return queries->castRay(ray, WorldQueries2D::Collect::Any, filter, nullptr);
}

void PhysicsWorld2D::raycastAll(const math::Ray2D& ray, std::vector<RaycastHit2D>& hits, const PhysicsQueryFilter2D& filter) {
    checkLive();
    static_cast<void>(queries->castRay(ray, WorldQueries2D::Collect::All, filter, &hits));
}

std::optional<RaycastHit2D> PhysicsWorld2D::castShape(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const PhysicsQueryFilter2D& filter) {
    checkLive();
    return queries->castShape(shape, start, motion, WorldQueries2D::Collect::Closest, filter, nullptr);
}

std::optional<RaycastHit2D> PhysicsWorld2D::castShapeAny(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const PhysicsQueryFilter2D& filter) {
    checkLive();
    return queries->castShape(shape, start, motion, WorldQueries2D::Collect::Any, filter, nullptr);
}

void PhysicsWorld2D::castShapeAll(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, std::vector<RaycastHit2D>& hits, const PhysicsQueryFilter2D& filter) {
    checkLive();
    static_cast<void>(queries->castShape(shape, start, motion, WorldQueries2D::Collect::All, filter, &hits));
}

void PhysicsWorld2D::overlapShape(const CollisionShape2D& shape, const Body2D::Transform& transform, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter) {
    checkLive();
    queries->overlapShape(shape, transform, bodies, filter);
}

void PhysicsWorld2D::queryPoint(math::Vec2 point, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter) {
    checkLive();
    queries->queryPoint(point, bodies, filter);
}

void PhysicsWorld2D::queryCircle(const math::Circle2D& circle, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter) {
    checkLive();
    queries->queryCircle(circle, bodies, filter);
}

void PhysicsWorld2D::queryRect(const math::Rect2D& rect, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter) {
    checkLive();
    queries->queryRect(rect, bodies, filter);
}

void PhysicsWorld2D::pick(math::Vec2 point, float radius, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter) {
    checkLive();
    queries->pick(point, radius, bodies, filter);
}

void PhysicsWorld2D::raycastBatch(RayBatch2D& batch, const PhysicsQueryFilter2D& filter) {
    checkLive();
    queries->raycastBatch(batch, filter);
}

void PhysicsWorld2D::raycastBatchAsync(const std::shared_ptr<RayBatch2D>& batch, const PhysicsQueryFilter2D& filter, std::function<void()> completion, core::Lifetime owner) {
    checkLive();
    queries->raycastBatchAsync(batch, filter, std::move(completion), std::move(owner));
}

std::uint64_t PhysicsWorld2D::computeStateHash() const {
    core::Fnv1a<std::uint64_t> hash(getSimulation().computeStateHash());
    for (const WorldHelper2D* helper : helpers) {
        helper->hashState(hash);
    }

    return hash.getValue();
}

std::uint64_t PhysicsWorld2D::computeLayoutHash() const {
    core::Fnv1a<std::uint64_t> hash(getSimulation().computeLayoutHash());
    hash.mix(static_cast<std::uint64_t>(helpers.size()));
    for (const WorldHelper2D* helper : helpers) {
        helper->hashLayout(hash);
    }

    return hash.getValue();
}

void PhysicsWorld2D::save(State& state) const {
    const Simulation2D& simulated = getSimulation();
    state.layout = computeLayoutHash();
    state.bytes.clear();
    simulated.saveState(state.bytes);

    state.values.clear();
    physics::StateBytes::write(state.values, lastStep);
    physics::StateBytes::writeList(state.values, std::span<const ContactRules2D::IgnoredCategories>(contactRules.ignoredCategories));
    physics::StateBytes::writeList(state.values, std::span<const ContactRules2D::IgnoredGroups>(contactRules.ignoredGroups));
    physics::StateBytes::writeList(state.values, std::span<const ContactRules2D::Material>(contactRules.materials));

    state.shapes.clear();
    simulated.collectBodies(shapedBodies);
    for (const Simulation2D::BodyId id : shapedBodies) {
        state.shapes.push_back(simulated.getBodyShape(id));
    }

    state.helperBytes.clear();
    for (const WorldHelper2D* helper : helpers) {
        helper->saveState(state.helperBytes);
    }
}

// The contact rules and the shapes come before the state of the simulation, which holds the parts, the mass and the contacts that the bodies had with them. The settings that the simulation restored take the place of those of the world, and the motion between steps and the events of the last step start again.
void PhysicsWorld2D::restore(const State& state) {
    checkLive();
    if (!state.isSaved()) {
        throw std::invalid_argument("No 2D physics world saved into this state. Save it with \"save\" before restoring it.");
    }

    if (state.layout != computeLayoutHash()) {
        throw std::invalid_argument("The state of the 2D physics world was saved from a world that holds other bodies or joints, or other characters, vehicles, force fields, fluids or grabbers. Restore it into a world that holds the same ones, made in the same order.");
    }

    finishReads();
    bool restored = restoreRules(state.values);
    restoreShapes(state);
    restored = restored && simulation->restoreState(state.bytes);

    settings = simulation->getSettings();
    if (settings.interpolate) {
        simulation->collectBodies(shapedBodies);
        for (const Simulation2D::BodyId body : shapedBodies) {
            restartMotion(body);
        }
    }

    events.contactsRead = false;
    events.sensorsRead = false;
    events.bodiesRead = false;
    jointBreaks.clear();
    countObjects();

    std::span<const std::byte> helperBytes = state.helperBytes;
    for (WorldHelper2D* helper : helpers) {
        restored = restored && helper->restoreState(helperBytes);
    }

    if (!restored || !helperBytes.empty()) {
        throw std::logic_error("Haylen hit an internal error while it restored the state of a 2D physics world. Please report it.");
    }
}

bool PhysicsWorld2D::restoreRules(std::span<const std::byte> values) {
    const bool ruled = !contactRules.empty();
    const bool read = physics::StateBytes::read(values, lastStep) && physics::StateBytes::readList(values, contactRules.ignoredCategories) && physics::StateBytes::readList(values, contactRules.ignoredGroups) && physics::StateBytes::readList(values, contactRules.materials);
    if (ruled == contactRules.empty()) {
        updateContactHandler();
    }

    return read && values.empty();
}

// Only a body whose shape, material, filter, sensor flag or events changed since the save builds its parts again.
void PhysicsWorld2D::restoreShapes(const State& state) {
    simulation->collectBodies(shapedBodies);
    for (std::size_t index = 0; index < shapedBodies.size(); ++index) {
        const Simulation2D::BodyShape& saved = state.shapes[index];
        if (saved != simulation->getBodyShape(shapedBodies[index])) {
            simulation->setBodyShape(shapedBodies[index], saved);
        }
    }
}

void PhysicsWorld2D::debugDraw(const debug::DebugDrawClient& target) const {
    getSimulation().debugDraw(target);
}

std::size_t PhysicsWorld2D::getBodyCount() const {
    return static_cast<std::size_t>(getSimulation().getStats().bodies);
}

std::size_t PhysicsWorld2D::getActiveBodyCount() const {
    return getSimulation().getActiveBodyCount();
}

WorldStats2D PhysicsWorld2D::getStats() const {
    WorldStats2D stats = getSimulation().getStats();
    stats.hookTime = hookTime;
    return stats;
}

} // namespace haylen::physics2d
