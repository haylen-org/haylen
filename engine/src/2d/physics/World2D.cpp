#include "haylen/2d/physics/World2D.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/physics/JointValidator2D.hpp"
#include "2d/physics/QueryJobs2D.hpp"
#include "2d/physics/ValueValidator2D.hpp"
#include "2d/physics/WorldQueries2D.hpp"
#include "2d/physics/WorldSlots2D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/port/Contract.hpp"

namespace haylen::physics2d {

debug::ObjectCounter& World2D::bodyCounter = *new debug::ObjectCounter("PhysicsBody2D", debug::ObjectCounter::Kind::Native);
debug::ObjectCounter& World2D::contactCounter = *new debug::ObjectCounter("PhysicsContact2D", debug::ObjectCounter::Kind::Native);

// The rules decide before the listeners, so a listener never hears a pair that the rules keep apart.
bool World2D::ListenerBridge::validate(Simulation2D::BodyId first, Simulation2D::BodyId second) {
    const Simulation2D& simulated = world.getSimulation();
    if (world.contactRules.ignores(simulated.getBodyShape(first).filter, simulated.getBodyShape(second).filter)) {
        return false;
    }

    const Body2D firstBody = world.toBody(first);
    const Body2D secondBody = world.toBody(second);
    return std::ranges::all_of(world.listeners, [&](ContactListener2D* listener) { return listener->validate(firstBody, secondBody); });
}

void World2D::ListenerBridge::adjust(const Simulation2D::Contact& contact, ContactListener2D::Settings& material) {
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

// The slot of the world comes last, once the backend made the simulation, so a world that fails to start holds none.
World2D::World2D(const WorldSettings2D& initial, Backend2D& source, core::JobSystem* jobSystem) : settings(initial), backend(source), jobs(jobSystem), queries(std::make_unique<WorldQueries2D>(*this)) {
    checkValues(settings);
    if (!(settings.pixelsPerMeter > 0.0F) || !std::isfinite(settings.pixelsPerMeter) || settings.subSteps < 1 || settings.subSteps > kMaxSubSteps || settings.threads < 1) {
        throw std::invalid_argument("A physics world needs positive pixels per meter, from 1 to " + std::to_string(kMaxSubSteps) + " sub-steps and at least one thread.");
    }

    if (settings.threads > 1 && jobSystem == nullptr) {
        throw std::invalid_argument("A physics world with more than one thread needs a job system.");
    }

    // A platform without threads besides the one of the frames, such as a page, steps every world on that thread.
    settings.threads = port::Contract::hasThreads() ? std::min(settings.threads, kMaxThreads) : 1;
    simulation = source.createSimulation(settings, jobSystem);
    settings = simulation->getSettings();
    key = WorldSlots2D::acquire();
}

void World2D::checkValues(const WorldSettings2D& value) {
    checkGravity(value.gravity);
    ValueValidator2D::checkPositive(value.contactHertz, kContactHertzMessage);
    ValueValidator2D::checkPositive(value.contactDampingRatio, kContactDampingMessage);
    for (const std::optional<float>& speed : {value.contactPushSpeed, value.maxLinearSpeed, value.restitutionThreshold, value.hitThreshold}) {
        ValueValidator2D::checkSpeed(speed.value_or(0.0F));
    }
}

math::Vec2 World2D::checkGravity(math::Vec2 value) {
    return ValueValidator2D::checkFinite(value, "The gravity of a 2D physics world must be a vector of two finite numbers.");
}

World2D::~World2D() {
    destroy();
}

void World2D::destroy() {
    if (isDestroyed()) {
        return;
    }

    finishReads();
    while (!destroyHooks.empty()) {
        const std::function<void()> hook = std::move(destroyHooks.front().second);
        destroyHooks.erase(destroyHooks.begin());
        hook();
    }

    for (const std::shared_ptr<Hook>& hook : hooks) {
        hook->removed = true;
    }

    WorldSlots2D::release(key);
    key = 0;
    hooks.clear();
    events = {};
    jointBreaks.clear();
    destroyedBodies.clear();
    chainTies.clear();
    motions.clear();
    listeners.clear();
    contactRules = {};
    simulation.reset();
    liveBodies.set(0);
    liveContacts.set(0);
}

const Simulation2D& World2D::getSimulation() const {
    checkLive();
    return *simulation;
}

void World2D::checkLive() const {
    if (isDestroyed()) {
        throw std::logic_error("The physics world was destroyed.");
    }
}

Simulation2D& World2D::changeSimulation() {
    checkLive();
    finishReads();
    return *simulation;
}

void World2D::finishReads() {
    for (const std::shared_ptr<QueryJobs2D>& reads : pendingReads) {
        reads->finish();
    }

    pendingReads.clear();
}

void World2D::configure(const WorldSettings2D& value) {
    Simulation2D& simulated = changeSimulation();
    settings = value;
    simulated.configure(settings);
}

Body2D World2D::toBody(Simulation2D::BodyId id) const noexcept {
    return id == 0 ? Body2D{} : Body2D(const_cast<World2D*>(this), id);
}

ContactEvent2D World2D::toContactEvent(const Simulation2D::Contact& contact) const noexcept {
    return {.first = toBody(contact.first), .second = toBody(contact.second), .firstShape = contact.firstShape, .secondShape = contact.secondShape, .normal = contact.normal, .speed = contact.speed, .points = contact.points, .pointCount = contact.pointCount};
}

SensorEvent2D World2D::toSensorEvent(const Simulation2D::Contact& contact) const noexcept {
    return {.sensor = toBody(contact.first), .visitor = toBody(contact.second), .sensorShape = contact.firstShape, .visitorShape = contact.secondShape};
}

Body2D World2D::addBody(const Body2D::Options& options) {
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
    countObjects();
    return body;
}

void World2D::countObjects() {
    const WorldStats2D stats = simulation->getStats();
    liveBodies.set(static_cast<std::size_t>(stats.bodies));
    liveContacts.set(static_cast<std::size_t>(stats.contacts));
}

Joint2D World2D::addJoint(Joint2D::Type type, const Body2D& first, const std::optional<Body2D>& second, const Joint2D::Options& options) {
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

void World2D::addContactListener(ContactListener2D& listener) {
    checkLive();
    if (std::ranges::find(listeners, &listener) != listeners.end()) {
        return;
    }

    listeners.push_back(&listener);
    updateContactHandler();
}

void World2D::removeContactListener(ContactListener2D& listener) {
    if (std::erase(listeners, &listener) > 0 && !isDestroyed()) {
        updateContactHandler();
    }
}

void World2D::setContactRules(ContactRules2D value) {
    checkLive();
    value.validate();
    contactRules = std::move(value);
    updateContactHandler();
}

void World2D::updateContactHandler() {
    const bool needed = !listeners.empty() || !contactRules.empty();
    changeSimulation().setContactHandler(needed ? &bridge : nullptr);
}

void World2D::addHelper(WorldHelper2D& helper) {
    if (std::ranges::find(helpers, &helper) == helpers.end()) {
        helpers.push_back(&helper);
    }
}

void World2D::removeHelper(WorldHelper2D& helper) noexcept {
    std::erase(helpers, &helper);
}

std::uint64_t World2D::addStepHook(StepPhase phase, StepHook hook) {
    checkLive();
    const std::uint64_t id = nextHook++;
    hooks.push_back(std::make_shared<Hook>(Hook{.id = id, .phase = phase, .function = std::move(hook)}));
    return id;
}

void World2D::removeStepHook(std::uint64_t id) {
    const auto found = std::ranges::find_if(hooks, [id](const std::shared_ptr<Hook>& hook) { return hook->id == id; });
    if (found == hooks.end()) {
        return;
    }

    (*found)->removed = true;
    hooks.erase(found);
}

std::uint64_t World2D::addDestroyHook(std::function<void()> hook) {
    checkLive();
    const std::uint64_t id = nextHook++;
    destroyHooks.emplace_back(id, std::move(hook));
    return id;
}

void World2D::removeDestroyHook(std::uint64_t id) {
    std::erase_if(destroyHooks, [id](const std::pair<std::uint64_t, std::function<void()>>& each) { return each.first == id; });
}

void World2D::tieToChain(const Joint2D& joint, std::span<const Joint2D> chain) {
    ChainTie& tie = chainTies.emplace_back();
    tie.joint = joint.getId();
    for (const Joint2D& link : chain) {
        tie.chain.push_back(link.getId());
    }
}

// Destroys the joints whose chains lost a link since the last step, so the pieces of a cut rope fall apart.
void World2D::releaseBrokenChains() {
    Simulation2D& simulated = changeSimulation();
    // clang-format off
    std::erase_if(chainTies, [&simulated](const ChainTie& tie) {
        if (!simulated.isJointValid(tie.joint)) {
            return true;
        }

        if (std::ranges::all_of(tie.chain, [&simulated](std::uint64_t link) { return simulated.isJointValid(link); })) {
            return false;
        }

        simulated.destroyJoint(tie.joint);
        return true;
    });
    // clang-format on
}

// A hook may add, remove or run hooks, so the phase runs a snapshot of them, holding each one while it runs.
void World2D::runHooks(StepPhase phase, float deltaSeconds) {
    const std::size_t base = runningHooks.size();
    const RunningScope scope(runningHooks, base);
    runningHooks.insert(runningHooks.end(), hooks.begin(), hooks.end());
    const std::size_t end = runningHooks.size();

    for (std::size_t index = base; index < end; ++index) {
        const std::shared_ptr<Hook> hook = runningHooks[index];
        if (!hook->removed && hook->phase == phase) {
            hook->function(deltaSeconds);
        }
    }
}

bool World2D::isDroppingThrough(const Body2D& body) const {
    return getSimulation().isDroppingThrough(body.getId());
}

// A hook before the step may start a batch of queries, so the step finishes the reads after the hooks.
void World2D::step(float deltaSeconds) {
    checkLive();
    ValueValidator2D::checkNotNegative(deltaSeconds, "A step of a 2D physics world takes a time of zero seconds or more.");
    releaseBrokenChains();
    const auto hooksStart = std::chrono::steady_clock::now();
    runHooks(StepPhase::Before, deltaSeconds);
    auto hookTime = std::chrono::steady_clock::now() - hooksStart;

    // A hook that destroyed the world ends the step.
    if (isDestroyed()) {
        return;
    }

    lastStep = deltaSeconds;
    changeSimulation().step(deltaSeconds);
    events.contactsRead = false;
    events.sensorsRead = false;
    collectJointBreaks();

    if (settings.interpolate) {
        recordMotion();
    }

    countObjects();

    const auto afterStart = std::chrono::steady_clock::now();
    runHooks(StepPhase::After, deltaSeconds);
    hookTime += std::chrono::steady_clock::now() - afterStart;
    hookMilliseconds = std::chrono::duration<float, std::milli>(hookTime).count();
}

void World2D::collectJointBreaks() {
    jointBreaks.clear();
    for (const Simulation2D::Break& broken : simulation->getJointBreaks()) {
        const std::optional<Body2D> second = broken.second ? std::optional(toBody(*broken.second)) : std::nullopt;
        jointBreaks.push_back({.joint = {this, broken.joint}, .first = toBody(broken.first), .second = second, .load = broken.load});
    }
}

// Keeps the transforms of the last two steps of every body that moved, indexed by the slot of the body.
void World2D::recordMotion() {
    ++motionStep;
    simulation->readMoves(moves);
    for (const Simulation2D::Move& move : moves) {
        const std::size_t slot = simulation->getBodySlot(move.body);
        if (slot >= motions.size()) {
            motions.resize(slot + 1);
        }

        Motion& motion = motions[slot];
        motion.previous = motion.id == move.body ? motion.current : move.transform;
        motion.current = move.transform;
        motion.id = move.body;
        motion.step = motionStep;
    }
}

Body2D::Transform World2D::blendMotion(const Body2D& body, float blend) const {
    const Body2D::Transform actual = simulation->getBodyTransform(body.getId());
    const std::size_t slot = simulation->getBodySlot(body.getId());
    if (slot >= motions.size()) {
        return actual;
    }

    const Motion& motion = motions[slot];
    if (motion.id != body.getId() || motion.step != motionStep || motion.current.position != actual.position || motion.current.rotation != actual.rotation) {
        return actual;
    }

    const float turn = std::remainder(motion.current.rotation - motion.previous.rotation, math::Math::kTau);
    return {.position = math::Vec2::lerp(motion.previous.position, motion.current.position, blend), .rotation = motion.previous.rotation + turn * blend};
}

Body2D::Transform World2D::getInterpolatedTransform(const Body2D& body, float blend) const {
    if (!settings.interpolate) {
        throw std::logic_error("Only a world created with interpolation blends the transforms of its bodies.");
    }

    if (body.getWorld() != this || !body.isValid()) {
        throw std::invalid_argument("Body transforms need live bodies of this world.");
    }

    return blendMotion(body, std::clamp(blend, 0.0F, 1.0F));
}

// A body that the app destroyed since the step is no longer listed.
void World2D::collectAwakeBodies(std::vector<Body2D>& bodies) {
    bodies.clear();
    const Simulation2D& stepped = getSimulation();
    stepped.readMoves(moves);
    for (const Simulation2D::Move& move : moves) {
        if (stepped.isBodyValid(move.body)) {
            bodies.push_back(toBody(move.body));
        }
    }
}

void World2D::readContacts(Simulation2D::Event kind, std::vector<ContactEvent2D>& target) const {
    simulation->readEvents(kind, events.read);
    target.clear();
    for (const Simulation2D::Contact& contact : events.read) {
        target.push_back(toContactEvent(contact));
    }
}

void World2D::readContactEvents() const {
    if (events.contactsRead) {
        return;
    }

    checkLive();
    events.contactsRead = true;
    readContacts(Simulation2D::Event::ContactBegin, events.contactBegins);
    readContacts(Simulation2D::Event::ContactEnd, events.contactEnds);
    readContacts(Simulation2D::Event::ContactHit, events.contactHits);
}

void World2D::readSensors(Simulation2D::Event kind, std::vector<SensorEvent2D>& target) const {
    simulation->readEvents(kind, events.read);
    target.clear();
    for (const Simulation2D::Contact& contact : events.read) {
        target.push_back(toSensorEvent(contact));
    }
}

void World2D::readSensorEvents() const {
    if (events.sensorsRead) {
        return;
    }

    checkLive();
    events.sensorsRead = true;
    readSensors(Simulation2D::Event::SensorBegin, events.sensorBegins);
    readSensors(Simulation2D::Event::SensorEnd, events.sensorEnds);
}

const std::vector<ContactEvent2D>& World2D::getContactBegins() const {
    readContactEvents();
    return events.contactBegins;
}

const std::vector<ContactEvent2D>& World2D::getContactEnds() const {
    readContactEvents();
    return events.contactEnds;
}

const std::vector<ContactEvent2D>& World2D::getContactHits() const {
    readContactEvents();
    return events.contactHits;
}

const std::vector<SensorEvent2D>& World2D::getSensorBegins() const {
    readSensorEvents();
    return events.sensorBegins;
}

const std::vector<SensorEvent2D>& World2D::getSensorEnds() const {
    readSensorEvents();
    return events.sensorEnds;
}

void World2D::takeDestroyedBodies(std::vector<std::uint64_t>& ids) {
    ids.insert(ids.end(), destroyedBodies.begin(), destroyedBodies.end());
    destroyedBodies.clear();
}

void World2D::forgetBody(std::uint64_t id) {
    destroyedBodies.push_back(id);
}

void World2D::checkTransforms(std::span<const Body2D> bodies, std::size_t valueCount) const {
    if (valueCount < bodies.size() * 3) {
        throw std::invalid_argument("Body transforms take three floats for each body.");
    }

    for (const Body2D& body : bodies) {
        if (body.getWorld() != this || !body.isValid()) {
            throw std::invalid_argument("Body transforms need live bodies of this world.");
        }
    }
}

void World2D::readTransforms(std::span<const Body2D> bodies, std::span<float> values, std::optional<float> blend) const {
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

void World2D::writeTransforms(std::span<const Body2D> bodies, std::span<const float> values) {
    checkTransforms(bodies, values.size());
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        ValueValidator2D::checkTransform({.position = {values[index * 3], values[index * 3 + 1]}, .rotation = values[index * 3 + 2]});
    }

    Simulation2D& simulated = changeSimulation();
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        simulated.setBodyTransform(bodies[index].getId(), {.position = {values[index * 3], values[index * 3 + 1]}, .rotation = values[index * 3 + 2]});
    }
}

void World2D::setGravity(math::Vec2 value) {
    WorldSettings2D changed = settings;
    changed.gravity = checkGravity(value);
    configure(changed);
    simulation->wakeAll();
}

void World2D::wakeAll() {
    changeSimulation().wakeAll();
}

void World2D::setSubSteps(int value) {
    if (value < 1 || value > kMaxSubSteps) {
        throw std::invalid_argument("A physics world takes from 1 to " + std::to_string(kMaxSubSteps) + " sub-steps.");
    }

    WorldSettings2D changed = settings;
    changed.subSteps = value;
    configure(changed);
}

void World2D::setContinuousEnabled(bool value) {
    WorldSettings2D changed = settings;
    changed.continuous = value;
    configure(changed);
}

void World2D::setSleepEnabled(bool value) {
    WorldSettings2D changed = settings;
    changed.sleepEnabled = value;
    configure(changed);
}

void World2D::setMaxLinearSpeed(float value) {
    WorldSettings2D changed = settings;
    changed.maxLinearSpeed = ValueValidator2D::checkSpeed(value);
    configure(changed);
}

void World2D::setContactHertz(float value) {
    WorldSettings2D changed = settings;
    changed.contactHertz = ValueValidator2D::checkPositive(value, kContactHertzMessage);
    configure(changed);
}

void World2D::setContactDampingRatio(float value) {
    WorldSettings2D changed = settings;
    changed.contactDampingRatio = ValueValidator2D::checkPositive(value, kContactDampingMessage);
    configure(changed);
}

void World2D::setContactPushSpeed(float value) {
    WorldSettings2D changed = settings;
    changed.contactPushSpeed = ValueValidator2D::checkSpeed(value);
    configure(changed);
}

void World2D::setRestitutionThreshold(float value) {
    WorldSettings2D changed = settings;
    changed.restitutionThreshold = ValueValidator2D::checkSpeed(value);
    configure(changed);
}

void World2D::setHitThreshold(float value) {
    WorldSettings2D changed = settings;
    changed.hitThreshold = ValueValidator2D::checkSpeed(value);
    configure(changed);
}

std::optional<RaycastHit2D> World2D::raycast(const math::Ray2D& ray, const QueryFilter2D& filter) {
    checkLive();
    return queries->castRay(ray, WorldQueries2D::Collect::Closest, filter, nullptr);
}

std::optional<RaycastHit2D> World2D::raycastAny(const math::Ray2D& ray, const QueryFilter2D& filter) {
    checkLive();
    return queries->castRay(ray, WorldQueries2D::Collect::Any, filter, nullptr);
}

void World2D::raycastAll(const math::Ray2D& ray, std::vector<RaycastHit2D>& hits, const QueryFilter2D& filter) {
    checkLive();
    static_cast<void>(queries->castRay(ray, WorldQueries2D::Collect::All, filter, &hits));
}

std::optional<RaycastHit2D> World2D::castShape(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const QueryFilter2D& filter) {
    checkLive();
    return queries->castShape(shape, start, motion, WorldQueries2D::Collect::Closest, filter, nullptr);
}

std::optional<RaycastHit2D> World2D::castShapeAny(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const QueryFilter2D& filter) {
    checkLive();
    return queries->castShape(shape, start, motion, WorldQueries2D::Collect::Any, filter, nullptr);
}

void World2D::castShapeAll(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, std::vector<RaycastHit2D>& hits, const QueryFilter2D& filter) {
    checkLive();
    static_cast<void>(queries->castShape(shape, start, motion, WorldQueries2D::Collect::All, filter, &hits));
}

void World2D::overlapShape(const CollisionShape2D& shape, const Body2D::Transform& transform, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    checkLive();
    queries->overlapShape(shape, transform, bodies, filter);
}

void World2D::queryPoint(math::Vec2 point, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    checkLive();
    queries->queryPoint(point, bodies, filter);
}

void World2D::queryCircle(const math::Circle2D& circle, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    checkLive();
    queries->queryCircle(circle, bodies, filter);
}

void World2D::queryRect(const math::Rect2D& rect, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    checkLive();
    queries->queryRect(rect, bodies, filter);
}

void World2D::pick(math::Vec2 point, float radius, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    checkLive();
    queries->pick(point, radius, bodies, filter);
}

void World2D::raycastBatch(RayBatch2D& batch, const QueryFilter2D& filter) {
    checkLive();
    queries->raycastBatch(batch, filter);
}

void World2D::raycastBatchAsync(const std::shared_ptr<RayBatch2D>& batch, const QueryFilter2D& filter, std::function<void()> completion, core::Lifetime owner) {
    checkLive();
    queries->raycastBatchAsync(batch, filter, std::move(completion), std::move(owner));
}

std::uint64_t World2D::computeStateHash() const {
    core::Fnv1a<std::uint64_t> hash(getSimulation().computeStateHash());
    for (const WorldHelper2D* helper : helpers) {
        helper->hashState(hash);
    }

    return hash.getValue();
}

std::uint64_t World2D::computeLayoutHash() const {
    core::Fnv1a<std::uint64_t> hash(getSimulation().computeLayoutHash());
    hash.mix(static_cast<std::uint64_t>(helpers.size()));
    for (const WorldHelper2D* helper : helpers) {
        helper->hashLayout(hash);
    }

    return hash.getValue();
}

void World2D::save(State& state) const {
    state.layout = computeLayoutHash();
    state.bytes.clear();
    getSimulation().saveState(state.bytes);

    state.helperBytes.clear();
    for (const WorldHelper2D* helper : helpers) {
        helper->saveState(state.helperBytes);
    }
}

// The settings that the simulation restored take the place of those of the world, and the motion between steps and the events of the last step start again.
void World2D::restore(const State& state) {
    checkLive();
    if (!state.isSaved()) {
        throw std::invalid_argument("No 2D physics world saved into this state. Save it with \"save\" before restoring it.");
    }

    if (state.layout != computeLayoutHash()) {
        throw std::invalid_argument("The state of the 2D physics world was saved from a world that holds other bodies, shapes or joints, or whose bodies changed their materials, filters, sensor flags or events since the save. Restore it into a world that holds the same ones, made in the same order.");
    }

    if (!changeSimulation().restoreState(state.bytes)) {
        throw std::logic_error("Haylen hit an internal error while it restored the state of a 2D physics world. Please report it.");
    }

    settings = simulation->getSettings();
    for (Motion& motion : motions) {
        motion.id = 0;
    }

    events.contactsRead = false;
    events.sensorsRead = false;
    jointBreaks.clear();
    countObjects();

    std::span<const std::byte> helperBytes = state.helperBytes;
    bool restored = true;
    for (WorldHelper2D* helper : helpers) {
        restored = restored && helper->restoreState(helperBytes);
    }

    if (!restored || !helperBytes.empty()) {
        throw std::logic_error("Haylen hit an internal error while it restored the state of a 2D physics world. Please report it.");
    }
}

void World2D::debugDraw(const debug::DebugDrawClient& target) const {
    getSimulation().drawDebug(target);
}

std::size_t World2D::getBodyCount() const {
    return static_cast<std::size_t>(getSimulation().getStats().bodies);
}

std::size_t World2D::getActiveBodyCount() const {
    return getSimulation().getActiveBodyCount();
}

WorldStats2D World2D::getStats() const {
    WorldStats2D stats = getSimulation().getStats();
    stats.hookMilliseconds = hookMilliseconds;
    return stats;
}

} // namespace haylen::physics2d
