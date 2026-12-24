#include "haylen/3d/physics/World.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/physics/ArticulationIslands3D.hpp"
#include "3d/physics/JointValidator.hpp"
#include "3d/physics/PortableState3D.hpp"
#include "3d/physics/QueryJobs3D.hpp"
#include "3d/physics/QueryValidator3D.hpp"
#include "3d/physics/WorldSlots.hpp"
#include "haylen/3d/physics/Articulation3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::physics3d {

debug::ObjectCounter& World::bodyCounter = *new debug::ObjectCounter("PhysicsBody3D", debug::ObjectCounter::Kind::Native);

void World::describe(core::TypeBuilder<World>& type) {
    const core::TypeDescriptor::Flags kept{.serialize = true, .inspect = true};
    type.name("PhysicsWorld3D");
    type.property<&World::getGravity, &World::setGravity>("gravity", {.flags = {.serialize = true, .animate = true, .inspect = true}, .unit = "meters per second squared"});
    type.property<&World::getCollisionSteps, &World::setCollisionSteps>("collisionSteps", {.flags = kept});
    type.property<&World::getVelocitySteps, &World::setVelocitySteps>("velocitySteps", {.flags = kept});
    type.property<&World::getPositionSteps, &World::setPositionSteps>("positionSteps", {.flags = kept});
    type.property<&World::isSleepEnabled, &World::setSleepEnabled>("sleepEnabled", {.flags = kept});
    type.property<&World::getTimeBeforeSleep, &World::setTimeBeforeSleep>("timeBeforeSleep", {.flags = kept, .unit = "seconds"});
    type.property<&World::getSleepVelocity, &World::setSleepVelocity>("sleepVelocity", {.flags = kept, .unit = "meters per second"});
    type.property<&World::getSpeculativeContactDistance, &World::setSpeculativeContactDistance>("speculativeContactDistance", {.flags = kept, .unit = "meters"});
    type.property<&World::getPenetrationSlop, &World::setPenetrationSlop>("penetrationSlop", {.flags = kept, .unit = "meters"});
    type.property<&World::getRestitutionThreshold, &World::setRestitutionThreshold>("restitutionThreshold", {.flags = kept, .unit = "meters per second"});
    type.property<&World::getHitThreshold, &World::setHitThreshold>("hitThreshold", {.flags = kept, .unit = "meters per second"});
    type.property<&World::hasEnhancedInternalEdgeRemoval, &World::setEnhancedInternalEdgeRemoval>("enhancedInternalEdgeRemoval", {.flags = kept});
    type.property<&World::getBackendName>("backend", {.flags = {.inspect = true}});
}

void World::checkStepTime(float deltaSeconds) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument("A step of a 3D physics world takes a time of zero seconds or more.");
    }
}

// The slot of the world comes last, once the backend made the simulation, so a world that fails to start holds none.
World::World(const WorldSettings& initial, Backend& source, core::JobSystem* jobSystem) : settings(initial), backend(source), jobs(jobSystem) {
    settings.validate();
    if (settings.threads > 1 && jobSystem == nullptr) {
        throw std::invalid_argument("A 3D physics world that steps on more than one thread needs the job system of the engine.");
    }

    simulation = source.createSimulation(settings, jobSystem);
    activeBodies.reserve(static_cast<std::size_t>(settings.maxBodies));
    if (settings.interpolate) {
        motions.resize(static_cast<std::size_t>(settings.maxBodies));
    }

    key = WorldSlots::acquire();
}

World::~World() {
    destroy();
}

// The helpers that hold parts of the simulation let go of them first, while the simulation still lives.
void World::destroy() noexcept {
    if (simulation == nullptr) {
        return;
    }

    finishReads();
    while (!destroyHooks.empty()) {
        const std::function<void()> hook = std::move(destroyHooks.front().second);
        destroyHooks.erase(destroyHooks.begin());
        hook();
    }

    WorldSlots::release(key);
    key = 0;
    hooks.clear();
    originHooks.clear();
    breakables.clear();
    softAttachments.clear();
    jointBreaks.clear();
    listeners.clear();
    contactRules = {};
    contactBegins.clear();
    contactPersists.clear();
    contactEnds.clear();
    contactHits.clear();
    sensorBegins.clear();
    sensorEnds.clear();
    wokenBodies.clear();
    sleepingBodies.clear();
    simulation.reset();
    bodyCounter.remove(bodyCount);
    bodyCount = 0;
}

Simulation& World::getSimulation() const {
    if (simulation == nullptr) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    return *simulation;
}

Body World::addBody(const Body::Options& options) {
    Simulation& simulated = changeSimulation();
    options.validate(getBackendName());

    Body::Options resolved = options;
    resolved.rotation = options.rotation.getNormalized();
    resolved.enhancedInternalEdgeRemoval = options.enhancedInternalEdgeRemoval.value_or(settings.enhancedInternalEdgeRemoval);
    return adoptBody(simulated.addBody(resolved));
}

SoftBody3D World::addSoftBody(const SoftBody3D::Options& options) {
    Simulation& simulated = changeSimulation();
    options.validate(getBackendName());

    SoftBody3D::Options resolved = options;
    resolved.rotation = options.rotation.getNormalized();
    const std::optional<Simulation::SoftBodyId> id = simulated.addSoftBody(resolved);
    if (!id) {
        throw std::length_error("The 3D physics world holds \"maxBodies\" bodies already, rigid and soft together. Raise \"maxBodies\" in the \"physics3d\" section of \"haylen.json\" or in the options of the world, or destroy bodies it no longer needs.");
    }

    return {this, key, *id};
}

void World::querySoftBodies(const math::Box3D& box, std::vector<SoftBody3D>& softBodies, std::uint32_t mask) {
    getSimulation().collectSoftBodies(box, mask, softBodyIds);
    softBodies.clear();
    for (const Simulation::SoftBodyId id : softBodyIds) {
        softBodies.emplace_back(this, key, id);
    }
}

void World::destroySoftBody(Simulation::SoftBodyId id) {
    changeSimulation().destroySoftBody(id);
    std::erase_if(softAttachments, [id](const SoftAttachment& each) { return each.softBody == id; });
}

// The vertex attaches where it stands now, in the space of the body.
void World::attachSoftVertex(Simulation::SoftBodyId softBody, std::uint32_t vertex, const Body& body) {
    Simulation& simulated = changeSimulation();
    const std::size_t count = simulated.getSoftBodyShape(softBody)->getVertexCount();
    softVertices.resize(count * 3);
    simulated.readSoftBodyVertices(softBody, SoftBody3D::VertexData::Position, softVertices);

    const math::Vec3 point{softVertices[vertex * 3], softVertices[vertex * 3 + 1], softVertices[vertex * 3 + 2]};
    const Body::Transform transform = simulated.getBodyTransform(body.getId());
    const math::Vec3 local = transform.rotation.getInverse().rotate(point - transform.position);
    detachSoftVertex(softBody, vertex);
    simulated.setSoftBodyVertexPinned(softBody, vertex, true);
    softAttachments.push_back({.softBody = softBody, .vertex = vertex, .body = body.getId(), .local = local});
}

void World::detachSoftVertex(Simulation::SoftBodyId softBody, std::uint32_t vertex) {
    const auto found = std::ranges::find_if(softAttachments, [softBody, vertex](const SoftAttachment& each) { return each.softBody == softBody && each.vertex == vertex; });
    if (found == softAttachments.end()) {
        return;
    }

    softAttachments.erase(found);
    simulation->setSoftBodyVertexPinned(softBody, vertex, true);
}

// The body moves its point at its velocity through the step, so the vertex reaches the point where the body carries it by the end of the step.
void World::moveAttachedVertices(float deltaSeconds) {
    if (deltaSeconds <= 0.0F) {
        return;
    }

    for (std::size_t index = 0; index < softAttachments.size();) {
        const SoftAttachment& attachment = softAttachments[index];
        if (!simulation->isSoftBodyValid(attachment.softBody)) {
            softAttachments[index] = softAttachments.back();
            softAttachments.pop_back();
            continue;
        }

        if (!simulation->isBodyValid(attachment.body)) {
            simulation->setSoftBodyVertexPinned(attachment.softBody, attachment.vertex, true);
            softAttachments[index] = softAttachments.back();
            softAttachments.pop_back();
            continue;
        }

        const Body::Transform transform = simulation->getBodyTransform(attachment.body);
        const math::Vec3 point = transform.position + transform.rotation.rotate(attachment.local);
        const math::Vec3 velocity = simulation->getVelocityAt(attachment.body, point);
        simulation->moveSoftBodyVertex(attachment.softBody, attachment.vertex, point + velocity * deltaSeconds, deltaSeconds);
        ++index;
    }
}

Body World::adoptBody(std::optional<Simulation::BodyId> id) {
    if (!id) {
        throw std::length_error("The 3D physics world holds \"maxBodies\" bodies already. Raise \"maxBodies\" in the \"physics3d\" section of \"haylen.json\" or in the options of the world, or destroy bodies it no longer needs.");
    }

    ++bodyCount;
    bodyCounter.add();
    return {this, key, *id};
}

void World::forgetBody(Simulation::BodyId id) {
    forgetMotion(id);
    destroyedBodies.push_back(id);
    --bodyCount;
    bodyCounter.remove();
}

void World::forgetMotion(Simulation::BodyId id) {
    if (motions.empty()) {
        return;
    }

    motions[simulation->getBodySlot(id)].id = 0;
}

void World::collectAwakeBodies(std::vector<Body>& bodies) {
    getSimulation().collectActiveBodies(activeBodies);
    bodies.clear();
    for (const Simulation::BodyId id : activeBodies) {
        bodies.push_back({this, key, id});
    }
}

void World::takeDestroyedBodies(std::vector<std::uint64_t>& ids) {
    ids.insert(ids.end(), destroyedBodies.begin(), destroyedBodies.end());
    destroyedBodies.clear();
}

void World::checkLive() const {
    static_cast<void>(getSimulation());
}

Simulation& World::changeSimulation() {
    Simulation& simulated = getSimulation();
    finishReads();
    return simulated;
}

bool World::PendingRead::isWaiting() const noexcept {
    return batch->casting && batch->casts == cast;
}

void World::finishReads() {
    for (const PendingRead& read : pendingReads) {
        read.jobs->finish();
    }

    std::erase_if(pendingReads, [](const PendingRead& read) { return !read.isWaiting(); });
}

// A hook before the step may start a batch of queries, so the step finishes the reads after the hooks. The articulations solve after every hook before the step, so the pushes that those hooks give the bodies that carry them reach their trees in the same step, and their islands go in the order they were made.
void World::step(float deltaSeconds) {
    checkLive();
    checkStepTime(deltaSeconds);
    const SteppingScope scope(stepping);
    runHooks(StepPhase::Before, deltaSeconds);
    if (simulation == nullptr) {
        return;
    }

    if (articulationIslands != nullptr) {
        articulationIslands->step(*this, articulations, deltaSeconds);
    }

    moveAttachedVertices(deltaSeconds);
    const Simulation::StepReport report = changeSimulation().step(deltaSeconds);
    if (articulationIslands != nullptr) {
        articulationIslands->rest();
    }

    lastStep = deltaSeconds;
    reportLimits(report);
    collectEvents();
    breakJoints();
    if (settings.interpolate) {
        recordMotion();
    }

    runHooks(StepPhase::After, deltaSeconds);
}

void World::checkJointBodies(Joint::Type type, const Body& first, const std::optional<Body>& second, const Joint::Options& options) const {
    const auto ours = [this](const Body& body) { return body.getWorldKey() == key && simulation->isBodyValid(body.getId()); };
    if (!ours(first) || (second && !ours(*second))) {
        throw std::invalid_argument("A 3D joint holds live bodies of its own world.");
    }

    if (second && *second == first) {
        throw std::invalid_argument("A 3D joint holds two different bodies, or one body and the world.");
    }

    const bool needsSecond = type == Joint::Type::Path || type == Joint::Type::Gear || type == Joint::Type::RackAndPinion || type == Joint::Type::Pulley;
    if (needsSecond && !second) {
        throw std::invalid_argument(std::format("A joint of the type \"{}\" needs a second body.", core::EnumNames<Joint::Type>::name(type)));
    }

    if (type != Joint::Type::Gear && type != Joint::Type::RackAndPinion) {
        return;
    }

    const Joint::Type secondType = type == Joint::Type::Gear ? Joint::Type::Hinge : Joint::Type::Slider;
    for (std::size_t index = 0; index < options.joints.size(); ++index) {
        const Joint& joint = options.joints[index];
        const Joint::Type expected = index == 0 ? Joint::Type::Hinge : secondType;
        if (joint.getWorldKey() != key || !simulation->isJointValid(joint.getId()) || simulation->getJointType(joint.getId()) != expected) {
            throw std::invalid_argument(std::format("A joint of the type \"{}\" takes as its joints {} of its own world.", core::EnumNames<Joint::Type>::name(type), type == Joint::Type::Gear ? "two live hinges" : "a live hinge and a live slider"));
        }
    }
}

Joint World::addJoint(Joint::Type type, const Body& first, const std::optional<Body>& second, const Joint::Options& options) {
    Simulation& simulated = changeSimulation();
    checkJointBodies(type, first, second, options);
    JointValidator::checkOptions(type, options);

    const std::optional<Simulation::BodyId> secondId = second ? std::optional<Simulation::BodyId>(second->getId()) : std::nullopt;
    const Simulation::JointId id = simulated.addJoint(type, first.getId(), secondId, options);
    if (options.breakForce || options.breakTorque) {
        breakables.push_back({.id = id, .limits = {.force = options.breakForce, .torque = options.breakTorque}});
    }

    return {this, key, id};
}

void World::destroyJoint(Simulation::JointId id) {
    changeSimulation().destroyJoint(id);
    std::erase_if(breakables, [id](const Breakable& each) { return each.id == id; });
}

World::BreakLimits World::getBreakLimits(Simulation::JointId id) const {
    const auto found = std::ranges::find_if(breakables, [id](const Breakable& each) { return each.id == id; });
    return found != breakables.end() ? found->limits : BreakLimits{};
}

void World::setBreakLimits(Simulation::JointId id, const BreakLimits& limits) {
    std::erase_if(breakables, [id](const Breakable& each) { return each.id == id; });
    if (limits.force || limits.torque) {
        breakables.push_back({.id = id, .limits = limits});
    }
}

// A joint that its body took with it leaves the list here, and a joint loaded past a limit is destroyed and recorded once.
void World::breakJoints() {
    jointBreaks.clear();
    for (std::size_t index = 0; index < breakables.size();) {
        const Breakable& breakable = breakables[index];
        if (!simulation->isJointValid(breakable.id)) {
            breakables[index] = breakables.back();
            breakables.pop_back();
            continue;
        }

        const Joint::Load load = simulation->getJointLoad(breakable.id);
        const bool forced = breakable.limits.force && load.force > *breakable.limits.force;
        const bool twisted = breakable.limits.torque && load.torque > *breakable.limits.torque;
        if (!forced && !twisted) {
            ++index;
            continue;
        }

        const auto [firstId, secondId] = simulation->getJointBodies(breakable.id);
        const std::optional<Body> second = secondId ? std::optional<Body>(Body{this, key, *secondId}) : std::nullopt;
        jointBreaks.push_back({.joint = {this, key, breakable.id}, .first = {this, key, firstId}, .second = second, .load = load});
        simulation->destroyJoint(breakable.id);
        breakables[index] = breakables.back();
        breakables.pop_back();
    }
}

std::uint64_t World::addStepHook(StepPhase phase, StepHook hook) {
    checkLive();
    const std::uint64_t id = nextHook++;
    hooks.push_back(std::make_shared<Hook>(Hook{.id = id, .phase = phase, .function = std::move(hook)}));
    return id;
}

void World::removeStepHook(std::uint64_t id) {
    const auto found = std::ranges::find_if(hooks, [id](const std::shared_ptr<Hook>& hook) { return hook->id == id; });
    if (found == hooks.end()) {
        return;
    }

    (*found)->removed = true;
    hooks.erase(found);
}

std::uint64_t World::addDestroyHook(std::function<void()> hook) {
    checkLive();
    const std::uint64_t id = nextHook++;
    destroyHooks.emplace_back(id, std::move(hook));
    return id;
}

void World::removeDestroyHook(std::uint64_t id) {
    std::erase_if(destroyHooks, [id](const std::pair<std::uint64_t, std::function<void()>>& each) { return each.first == id; });
}

std::uint64_t World::addOriginHook(OriginHook hook) {
    checkLive();
    const std::uint64_t id = nextHook++;
    originHooks.emplace_back(id, std::move(hook));
    return id;
}

void World::removeOriginHook(std::uint64_t id) {
    std::erase_if(originHooks, [id](const std::pair<std::uint64_t, OriginHook>& each) { return each.first == id; });
}

// A hook may add or remove hooks, so the hooks run from a copy, and a hook that a hook before it removed or a destroyed world stops the run.
void World::shiftOrigin(math::Vec3 offset) {
    if (!offset.isFinite()) {
        throw std::invalid_argument("The offset of the origin of a 3D physics world must be a vector of three finite numbers.");
    }

    if (stepping) {
        throw std::logic_error("The origin of a 3D physics world cannot move inside a step of the world. Move it before or after the step.");
    }

    changeSimulation().shiftOrigin(offset);
    origin += math::DVec3::fromVec3(offset);
    for (const PendingRead& read : pendingReads) {
        if (read.isWaiting()) {
            read.batch->shift(offset);
        }
    }

    for (std::vector<ContactEvent3D>* contacts : {&contactBegins, &contactPersists, &contactEnds, &contactHits}) {
        for (ContactEvent3D& contact : *contacts) {
            for (ContactPoint3D& point : contact.points) {
                point.point -= offset;
            }
        }
    }

    for (Motion& motion : motions) {
        motion.previous.position -= offset;
        motion.current.position -= offset;
    }

    const std::vector<std::pair<std::uint64_t, OriginHook>> running = originHooks;
    for (const auto& [id, hook] : running) {
        const bool present = std::ranges::any_of(originHooks, [id](const std::pair<std::uint64_t, OriginHook>& each) { return each.first == id; });
        if (simulation == nullptr || !present) {
            continue;
        }

        hook(offset);
    }
}

// The simulation moves by floats, which hold a move of whole meters exactly up to thousands of kilometers, so a longer or a finer one takes a few moves until nothing is left.
void World::setOrigin(math::DVec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The origin of a 3D physics world must be a point of three finite numbers.");
    }

    for (math::Vec3 offset = (value - origin).toVec3(); offset != math::Vec3{} && simulation != nullptr; offset = (value - origin).toVec3()) {
        shiftOrigin(offset);
    }

    origin = value;
}

// A hook may add, remove or run hooks and destroy the world, so the phase runs a snapshot of them, holding each one while it runs, and stops once the world is gone.
void World::runHooks(StepPhase phase, float deltaSeconds) {
    const std::size_t base = runningHooks.size();
    const RunningScope scope(runningHooks, base);
    runningHooks.insert(runningHooks.end(), hooks.begin(), hooks.end());
    const std::size_t end = runningHooks.size();

    for (std::size_t index = base; index < end && simulation != nullptr; ++index) {
        const std::shared_ptr<Hook> hook = runningHooks[index];
        if (!hook->removed && hook->phase == phase) {
            hook->function(deltaSeconds);
        }
    }
}

// A body that moved in the step before keeps its transform of that step as the previous one, and a body seen moving for the first time starts from where it is.
void World::recordMotion() {
    ++motionStep;
    simulation->collectActiveBodies(activeBodies);
    for (const Simulation::BodyId id : activeBodies) {
        Motion& motion = motions[simulation->getBodySlot(id)];
        const Body::Transform current = simulation->getBodyTransform(id);
        const bool continues = motion.id == id && motion.step + 1 == motionStep;
        motion.previous = continues ? motion.current : current;
        motion.current = current;
        motion.id = id;
        motion.step = motionStep;
    }
}

Body::Transform World::blendMotion(Simulation::BodyId id, float blend) const {
    const Motion& motion = motions[simulation->getBodySlot(id)];
    if (motion.id != id || motion.step != motionStep) {
        return simulation->getBodyTransform(id);
    }

    return {.position = math::Vec3::lerp(motion.previous.position, motion.current.position, blend), .rotation = math::Quat::slerp(motion.previous.rotation, motion.current.rotation, blend)};
}

Body::Transform World::getInterpolatedTransform(const Body& body, float blend) const {
    if (!settings.interpolate) {
        throw std::logic_error("Only a 3D physics world made with \"interpolate\" blends the transforms of its bodies.");
    }

    if (body.getWorldKey() != key || !body.isValid()) {
        throw std::invalid_argument("Body transforms need live bodies of this world.");
    }

    return blendMotion(body.getId(), std::clamp(blend, 0.0F, 1.0F));
}

void World::checkTransforms(std::span<const Body> bodies, std::size_t valueCount) const {
    checkLive();
    if (valueCount < bodies.size() * kTransformFloats) {
        throw std::invalid_argument("Body transforms take seven floats for each body.");
    }

    for (const Body& body : bodies) {
        if (body.getWorldKey() != key || !simulation->isBodyValid(body.getId())) {
            throw std::invalid_argument("Body transforms need live bodies of this world.");
        }
    }
}

void World::collectIds(std::span<const Body> bodies) const {
    transformIds.clear();
    for (const Body& body : bodies) {
        transformIds.push_back(body.getId());
    }
}

void World::readTransforms(std::span<const Body> bodies, std::span<float> values, std::optional<float> blend) const {
    checkTransforms(bodies, values.size());
    if (blend && !settings.interpolate) {
        throw std::logic_error("Only a 3D physics world made with \"interpolate\" blends the transforms of its bodies.");
    }

    if (!blend) {
        collectIds(bodies);
        simulation->readBodyTransforms(transformIds, values.first(bodies.size() * kTransformFloats));
        return;
    }

    const float amount = std::clamp(*blend, 0.0F, 1.0F);
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const Body::Transform transform = blendMotion(bodies[index].getId(), amount);
        const std::span<float> target = values.subspan(index * kTransformFloats, kTransformFloats);
        target[0] = transform.position.x;
        target[1] = transform.position.y;
        target[2] = transform.position.z;
        target[3] = transform.rotation.x;
        target[4] = transform.rotation.y;
        target[5] = transform.rotation.z;
        target[6] = transform.rotation.w;
    }
}

// The rotations are normalized here, so a buffer of rotations that drifted from a length of one still places the bodies.
void World::writeTransforms(std::span<const Body> bodies, std::span<const float> values) {
    checkTransforms(bodies, values.size());
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const std::span<const float> source = values.subspan(index * kTransformFloats, kTransformFloats);
        const math::Vec3 position{source[0], source[1], source[2]};
        const math::Quat rotation{source[3], source[4], source[5], source[6]};
        if (!position.isFinite() || !std::isfinite(rotation.getLength()) || rotation.getLength() <= 0.0F) {
            throw std::invalid_argument("Body transforms take finite positions and rotations that are not zero.");
        }
    }

    collectIds(bodies);
    changeSimulation().writeBodyTransforms(transformIds, values.first(bodies.size() * kTransformFloats));
    for (const Simulation::BodyId id : transformIds) {
        forgetMotion(id);
    }
}

// A full cache leaves contacts out of the step, so bodies may sink into each other, so each is a limit of the settings that the developer raises.
void World::reportLimits(const Simulation::StepReport& report) {
    if (report.bodyPairsFull && !reported.bodyPairsFull) {
        reported.bodyPairsFull = true;
        core::Log::warning("A step of a 3D physics world found more pairs of touching bodies than \"maxBodyPairs\" holds, so it left contacts out. Raise \"maxBodyPairs\" in the \"physics3d\" section of \"haylen.json\" or in the options of the world.");
    }

    if (report.contactConstraintsFull && !reported.contactConstraintsFull) {
        reported.contactConstraintsFull = true;
        core::Log::warning("A step of a 3D physics world found more contacts than \"maxContactConstraints\" holds, so it left contacts out. Raise \"maxContactConstraints\" in the \"physics3d\" section of \"haylen.json\" or in the options of the world.");
    }
}

void World::reconfigure(const WorldSettings& changed) {
    Simulation& simulated = changeSimulation();
    changed.validate();
    simulated.configure(changed);
    settings = changed;
}

void World::setGravity(math::Vec3 value) {
    WorldSettings changed = settings;
    changed.gravity = value;
    reconfigure(changed);
}

void World::setCollisionSteps(int value) {
    WorldSettings changed = settings;
    changed.collisionSteps = value;
    reconfigure(changed);
}

void World::setVelocitySteps(int value) {
    WorldSettings changed = settings;
    changed.velocitySteps = value;
    reconfigure(changed);
}

void World::setPositionSteps(int value) {
    WorldSettings changed = settings;
    changed.positionSteps = value;
    reconfigure(changed);
}

void World::setSleepEnabled(bool value) {
    WorldSettings changed = settings;
    changed.sleepEnabled = value;
    reconfigure(changed);
}

void World::setTimeBeforeSleep(float value) {
    WorldSettings changed = settings;
    changed.timeBeforeSleep = value;
    reconfigure(changed);
}

void World::setSleepVelocity(float value) {
    WorldSettings changed = settings;
    changed.sleepVelocity = value;
    reconfigure(changed);
}

void World::setSpeculativeContactDistance(float value) {
    WorldSettings changed = settings;
    changed.speculativeContactDistance = value;
    reconfigure(changed);
}

void World::setPenetrationSlop(float value) {
    WorldSettings changed = settings;
    changed.penetrationSlop = value;
    reconfigure(changed);
}

void World::setRestitutionThreshold(float value) {
    WorldSettings changed = settings;
    changed.restitutionThreshold = value;
    reconfigure(changed);
}

void World::setHitThreshold(float value) {
    WorldSettings changed = settings;
    changed.hitThreshold = value;
    reconfigure(changed);
}

WorldStats World::getStats() const {
    return getSimulation().getStats();
}

void World::drawDebug(const debug::DebugDrawClient& target) const {
    if (isDestroyed()) {
        return;
    }

    getSimulation().drawDebug(target);
}

// The trees of the articulations join the hash of the simulation, so a world without them keeps the hash of its simulation.
std::uint64_t World::computeStateHash() const {
    const std::uint64_t simulated = getSimulation().computeStateHash();
    if (articulations.empty()) {
        return simulated;
    }

    core::Fnv1a<std::uint64_t> hash(simulated);
    for (const Articulation3D* articulation : articulations) {
        articulation->mixState(hash);
    }

    return hash.getValue();
}

void World::save(WorldState3D& state) const {
    checkLive();
    const Simulation& simulated = getSimulation();
    state.layout = simulated.computeLayoutHash();
    state.origin = origin;
    state.bytes.clear();
    simulated.saveState(state.bytes);
    state.velocities.clear();
    for (const Character3D* character : characters) {
        state.velocities.push_back(character->velocity);
    }

    state.articulations.clear();
    for (const Articulation3D* articulation : articulations) {
        articulation->writeState(state.articulations);
    }
}

void World::restore(const WorldState3D& state) {
    checkLive();
    if (!state.isSaved()) {
        throw std::invalid_argument("No 3D physics world saved into this state. Save it with \"save\" before restoring it.");
    }

    std::size_t articulated = 0;
    for (const Articulation3D* articulation : articulations) {
        articulated += articulation->getStateSize();
    }

    if (state.layout != getSimulation().computeLayoutHash() || state.velocities.size() != characters.size() || state.articulations.size() != articulated) {
        throw std::invalid_argument("The state of the 3D physics world was saved from a world that holds other bodies, soft bodies, joints, vehicles, characters or articulations. Restore it into a world that holds the same ones, made in the same order.");
    }

    // What helpers keep in the world moves to the origin of the state with the bodies, which then take their places of the state.
    setOrigin(state.origin);
    if (!changeSimulation().restoreState(state.bytes)) {
        throw std::logic_error("Haylen hit an internal error while it restored the state of a 3D physics world. Please report it.");
    }

    for (std::size_t index = 0; index < characters.size(); ++index) {
        characters[index]->velocity = state.velocities[index];
    }

    std::size_t offset = 0;
    for (Articulation3D* articulation : articulations) {
        const std::size_t size = articulation->getStateSize();
        articulation->readState(std::span<const float>(state.articulations).subspan(offset, size));
        offset += size;
    }

    for (Motion& motion : motions) {
        motion.id = 0;
    }

    collectEvents();
}

void World::encode(std::vector<std::byte>& bytes) const {
    checkLive();
    PortableState3D::save(*this, bytes);
}

void World::decode(std::span<const std::byte> bytes) {
    checkLive();
    PortableState3D::restore(*this, bytes);
    for (Motion& motion : motions) {
        motion.id = 0;
    }
}

ContactEvent3D World::makeContact(const Simulation::Event& event) {
    return {.first = {this, key, event.first}, .second = {this, key, event.second}, .normal = event.normal, .speed = event.speed, .tangentImpulse = event.tangentImpulse, .points = event.points, .pointCount = event.pointCount};
}

void World::collectEvents() {
    contactBegins.clear();
    contactPersists.clear();
    contactEnds.clear();
    contactHits.clear();
    sensorBegins.clear();
    sensorEnds.clear();
    wokenBodies.clear();
    sleepingBodies.clear();
    for (const Simulation::Event& event : simulation->getEvents()) {
        switch (event.kind) {
        case Simulation::Event::Kind::ContactBegin:
            contactBegins.push_back(makeContact(event));
            break;
        case Simulation::Event::Kind::ContactPersist:
            contactPersists.push_back(makeContact(event));
            break;
        case Simulation::Event::Kind::ContactEnd:
            contactEnds.push_back(makeContact(event));
            break;
        case Simulation::Event::Kind::Hit:
            contactHits.push_back(makeContact(event));
            break;
        case Simulation::Event::Kind::SensorBegin:
            sensorBegins.push_back({.sensor = {this, key, event.first}, .visitor = {this, key, event.second}});
            break;
        case Simulation::Event::Kind::SensorEnd:
            sensorEnds.push_back({.sensor = {this, key, event.first}, .visitor = {this, key, event.second}});
            break;
        case Simulation::Event::Kind::Wake:
            wokenBodies.push_back({this, key, event.first});
            break;
        case Simulation::Event::Kind::Sleep:
            sleepingBodies.push_back({this, key, event.first});
            break;
        }
    }
}

void World::addContactListener(ContactListener3D& listener) {
    checkLive();
    if (std::ranges::find(listeners, &listener) == listeners.end()) {
        listeners.push_back(&listener);
    }

    updateContactHandler();
}

void World::removeContactListener(ContactListener3D& listener) {
    checkLive();
    std::erase(listeners, &listener);
    updateContactHandler();
}

void World::setContactRules(ContactRules3D value) {
    checkLive();
    value.validate();
    contactRules = std::move(value);
    updateContactHandler();
}

// The simulation asks the bridge only while the world holds listeners or rules.
void World::updateContactHandler() {
    const bool needed = !listeners.empty() || !contactRules.empty();
    changeSimulation().setContactHandler(needed ? &bridge : nullptr);
}

// The rules decide before the listeners, so a listener never hears a pair that the rules keep apart.
bool World::ListenerBridge::validate(Simulation::BodyId first, Simulation::BodyId second) {
    const Simulation& simulated = world.getSimulation();
    if (world.contactRules.ignores(simulated.getBodyFilter(first), simulated.getBodyFilter(second))) {
        return false;
    }

    const Body firstBody{&world, world.key, first};
    const Body secondBody{&world, world.key, second};
    return std::ranges::all_of(world.listeners, [&](ContactListener3D* listener) { return listener->validate(firstBody, secondBody); });
}

void World::ListenerBridge::adjust(const Simulation::Event& contact, ContactListener3D::Settings& material) {
    const Simulation& simulated = world.getSimulation();
    world.contactRules.adjust(simulated.getBodyFilter(contact.first), simulated.getBodyFilter(contact.second), material);
    if (world.listeners.empty()) {
        return;
    }

    const ContactEvent3D event = world.makeContact(contact);
    for (ContactListener3D* listener : world.listeners) {
        listener->adjust(event, material);
    }
}

Simulation::QueryFilter World::resolveFilter(const PhysicsQueryFilter3D& filter) {
    ignoredIds.clear();
    for (const Body& body : filter.ignore) {
        if (body.getWorldKey() != key || !simulation->isBodyValid(body.getId())) {
            throw std::invalid_argument("The bodies that a 3D physics query ignores must be live bodies of its world.");
        }

        ignoredIds.push_back(body.getId());
    }

    return {.mask = filter.mask, .sensors = filter.sensors, .ignored = ignoredIds};
}

// No body lies past the bounds of every body, so a ray reaches no farther than the far side of those bounds, which also gives a ray without end a length.
std::optional<float> World::reachOf(const math::Ray3D& ray, const math::Box3D& bounds) {
    if (ray.length <= 0.0F || bounds.isEmpty()) {
        return std::nullopt;
    }

    const float farSide = (bounds.getCenter() - ray.origin).getLength() + bounds.getHalfExtents().getLength();
    return std::min(ray.length, farSide);
}

RaycastHit3D World::makeHit(const Simulation::Hit& hit, float castLength, float reach) {
    const float distance = hit.fraction * reach;
    const float fraction = std::isinf(castLength) ? 0.0F : distance / castLength;
    return {.hit = {.point = hit.point, .normal = hit.normal, .distance = distance, .fraction = fraction}, .body = {this, key, hit.body}, .shape = hit.child};
}

std::optional<RaycastHit3D> World::castRay(const math::Ray3D& ray, Simulation::Collect collect, const PhysicsQueryFilter3D& filter) {
    const Simulation& simulated = getSimulation();
    QueryValidator3D::checkRay(ray);
    const Simulation::QueryFilter resolved = resolveFilter(filter);
    const std::optional<float> reach = reachOf(ray, simulated.getBounds());
    if (!reach) {
        return std::nullopt;
    }

    const std::optional<Simulation::Hit> hit = simulated.castRay({.origin = ray.origin, .direction = ray.direction, .length = *reach}, collect, resolved);
    if (!hit) {
        return std::nullopt;
    }

    return makeHit(*hit, ray.length, *reach);
}

std::optional<RaycastHit3D> World::raycast(const math::Ray3D& ray, const PhysicsQueryFilter3D& filter) {
    return castRay(ray, Simulation::Collect::Closest, filter);
}

std::optional<RaycastHit3D> World::raycastAny(const math::Ray3D& ray, const PhysicsQueryFilter3D& filter) {
    return castRay(ray, Simulation::Collect::Any, filter);
}

void World::raycastAll(const math::Ray3D& ray, std::vector<RaycastHit3D>& hits, const PhysicsQueryFilter3D& filter) {
    const Simulation& simulated = getSimulation();
    QueryValidator3D::checkRay(ray);
    const Simulation::QueryFilter resolved = resolveFilter(filter);
    hits.clear();
    const std::optional<float> reach = reachOf(ray, simulated.getBounds());
    if (!reach) {
        return;
    }

    simulated.castRayAll({.origin = ray.origin, .direction = ray.direction, .length = *reach}, resolved, queryHits);
    for (const Simulation::Hit& hit : queryHits) {
        hits.push_back(makeHit(hit, ray.length, *reach));
    }
}

void World::checkShapeQuery(const CollisionShape3D& shape, const Body::Transform& transform) const {
    checkLive();
    QueryValidator3D::checkShape(shape, getBackendName());
    QueryValidator3D::checkTransform(transform);
}

std::optional<RaycastHit3D> World::castShape(const CollisionShape3D& shape, const Body::Transform& start, math::Vec3 motion, Simulation::Collect collect, const PhysicsQueryFilter3D& filter) {
    checkShapeQuery(shape, start);
    QueryValidator3D::checkMotion(motion);
    const Simulation::QueryFilter resolved = resolveFilter(filter);
    const float length = motion.getLength();
    if (length <= 0.0F) {
        return std::nullopt;
    }

    const std::optional<Simulation::Hit> hit = simulation->castShape(shape, {.position = start.position, .rotation = start.rotation.getNormalized()}, motion, collect, resolved);
    if (!hit) {
        return std::nullopt;
    }

    return makeHit(*hit, length, length);
}

std::optional<RaycastHit3D> World::castShape(const CollisionShape3D& shape, const Body::Transform& start, math::Vec3 motion, const PhysicsQueryFilter3D& filter) {
    return castShape(shape, start, motion, Simulation::Collect::Closest, filter);
}

std::optional<RaycastHit3D> World::castShapeAny(const CollisionShape3D& shape, const Body::Transform& start, math::Vec3 motion, const PhysicsQueryFilter3D& filter) {
    return castShape(shape, start, motion, Simulation::Collect::Any, filter);
}

void World::castShapeAll(const CollisionShape3D& shape, const Body::Transform& start, math::Vec3 motion, std::vector<RaycastHit3D>& hits, const PhysicsQueryFilter3D& filter) {
    checkShapeQuery(shape, start);
    QueryValidator3D::checkMotion(motion);
    const Simulation::QueryFilter resolved = resolveFilter(filter);
    hits.clear();
    const float length = motion.getLength();
    if (length <= 0.0F) {
        return;
    }

    simulation->castShapeAll(shape, {.position = start.position, .rotation = start.rotation.getNormalized()}, motion, resolved, queryHits);
    for (const Simulation::Hit& hit : queryHits) {
        hits.push_back(makeHit(hit, length, length));
    }
}

void World::collideShape(const CollisionShape3D& shape, const Body::Transform& transform, std::vector<ShapeHit3D>& hits, const PhysicsQueryFilter3D& filter) {
    checkShapeQuery(shape, transform);
    const Simulation::QueryFilter resolved = resolveFilter(filter);
    simulation->collideShape(shape, {.position = transform.position, .rotation = transform.rotation.getNormalized()}, resolved, queryHits);
    hits.clear();
    for (const Simulation::Hit& hit : queryHits) {
        hits.push_back({.body = {this, key, hit.body}, .point = hit.point, .normal = hit.normal, .depth = hit.depth, .shape = hit.child});
    }
}

void World::collideContacts(const CollisionShape3D& shape, const Body::Transform& transform, std::vector<ShapeHit3D>& hits, const PhysicsQueryFilter3D& filter) {
    checkShapeQuery(shape, transform);
    const Simulation::QueryFilter resolved = resolveFilter(filter);
    simulation->collideContacts(shape, {.position = transform.position, .rotation = transform.rotation.getNormalized()}, resolved, queryHits);
    hits.clear();
    for (const Simulation::Hit& hit : queryHits) {
        hits.push_back({.body = {this, key, hit.body}, .point = hit.point, .normal = hit.normal, .depth = hit.depth, .shape = hit.child});
    }
}

void World::takeBodies(std::vector<Body>& bodies) {
    bodies.clear();
    for (const Simulation::BodyId id : queryBodies) {
        bodies.push_back({this, key, id});
    }
}

void World::overlapShape(const CollisionShape3D& shape, const Body::Transform& transform, std::vector<Body>& bodies, const PhysicsQueryFilter3D& filter) {
    checkShapeQuery(shape, transform);
    const Simulation::QueryFilter resolved = resolveFilter(filter);
    simulation->collideShape(shape, {.position = transform.position, .rotation = transform.rotation.getNormalized()}, resolved, queryHits);
    queryBodies.clear();
    for (const Simulation::Hit& hit : queryHits) {
        queryBodies.push_back(hit.body);
    }

    std::ranges::sort(queryBodies);
    const auto repeated = std::ranges::unique(queryBodies);
    queryBodies.erase(repeated.begin(), repeated.end());
    takeBodies(bodies);
}

void World::queryPoint(math::Vec3 point, std::vector<Body>& bodies, const PhysicsQueryFilter3D& filter) {
    const Simulation& simulated = getSimulation();
    QueryValidator3D::checkPoint("point", point);
    simulated.collidePoint(point, resolveFilter(filter), queryBodies);
    takeBodies(bodies);
}

// A sphere without a radius is a point, which the shape of a sphere cannot be.
void World::querySphere(const math::Sphere3D& sphere, std::vector<Body>& bodies, const PhysicsQueryFilter3D& filter) {
    const Simulation& simulated = getSimulation();
    QueryValidator3D::checkSphere(sphere);
    const Simulation::QueryFilter resolved = resolveFilter(filter);
    if (sphere.radius > 0.0F) {
        simulated.collideSphere(sphere, resolved, queryBodies);
    } else {
        simulated.collidePoint(sphere.center, resolved, queryBodies);
    }

    takeBodies(bodies);
}

void World::queryBox(const math::Box3D& box, std::vector<Body>& bodies, const PhysicsQueryFilter3D& filter) {
    const Simulation& simulated = getSimulation();
    QueryValidator3D::checkBox(box);
    simulated.overlapBounds(box, resolveFilter(filter), queryBodies);
    takeBodies(bodies);
}

math::Box3D World::prepareBatch(const RayBatch3D& batch) const {
    const Simulation& simulated = getSimulation();
    batch.requireIdle();
    for (const math::Ray3D& ray : batch.rays) {
        QueryValidator3D::checkRay(ray);
    }

    return simulated.getBounds();
}

void World::castBatchRays(RayBatch3D& batch, std::size_t begin, std::size_t end, const Simulation::QueryFilter& filter, const math::Box3D& bounds) {
    for (std::size_t index = begin; index < end; ++index) {
        const math::Ray3D& ray = batch.rays[index];
        std::optional<RaycastHit3D>& result = batch.hits[index];
        result.reset();
        const std::optional<float> reach = reachOf(ray, bounds);
        if (!reach) {
            continue;
        }

        const std::optional<Simulation::Hit> hit = simulation->castRay({.origin = ray.origin, .direction = ray.direction, .length = *reach}, Simulation::Collect::Closest, filter);
        if (hit) {
            result = makeHit(*hit, ray.length, *reach);
        }
    }
}

void World::raycastBatch(RayBatch3D& batch, const PhysicsQueryFilter3D& filter) {
    const math::Box3D bounds = prepareBatch(batch);
    const Simulation::QueryFilter resolved = resolveFilter(filter);
    if (jobs == nullptr || batch.size() <= kBatchChunk) {
        castBatchRays(batch, 0, batch.size(), resolved, bounds);
        return;
    }

    // clang-format off
    jobs->parallelFor(0, batch.size(), kBatchChunk, [this, &batch, &resolved, &bounds](std::size_t begin, std::size_t end) {
        castBatchRays(batch, begin, end, resolved, bounds);
    });
    // clang-format on
}

// The batch keeps its own copy of the bodies it ignores, since the filter of the call ends before the batch.
void World::raycastBatchAsync(const std::shared_ptr<RayBatch3D>& batch, const PhysicsQueryFilter3D& filter, std::function<void()> completion, core::Lifetime owner) {
    if (jobs == nullptr) {
        throw std::logic_error("A 3D physics world casts a ray batch in the background only with the job system of the engine.");
    }

    const math::Box3D bounds = prepareBatch(*batch);
    const Simulation::QueryFilter resolved = resolveFilter(filter);
    std::erase_if(pendingReads, [](const PendingRead& read) { return !read.isWaiting(); });
    auto ignored = std::make_shared<const std::vector<Simulation::BodyId>>(resolved.ignored.begin(), resolved.ignored.end());
    batch->casting = true;
    ++batch->casts;

    // clang-format off
    std::function<void()> deliver = [batch, completion = std::move(completion), owner = std::move(owner)] {
        batch->casting = false;
        if (!owner.isEnded()) {
            completion();
        }
    };
    // clang-format on
    QueryJobs3D::End end = [system = jobs, deliver] { system->postToFrame(deliver); };
    if (batch->size() == 0) {
        end();
        return;
    }

    const Simulation::QueryFilter owned{.mask = resolved.mask, .sensors = resolved.sensors, .ignored = *ignored};
    // clang-format off
    QueryJobs3D::Chunk chunk = [this, batch, ignored, owned, bounds](std::size_t begin, std::size_t chunkEnd) {
        castBatchRays(*batch, begin, chunkEnd, owned, bounds);
    };
    // clang-format on
    auto reads = std::make_shared<QueryJobs3D>(batch->size(), kBatchChunk, std::move(chunk), std::move(end));
    pendingReads.push_back({.jobs = reads, .batch = batch, .cast = batch->casts});
    const std::size_t workers = std::min(jobs->getWorkerCount(), (batch->size() + kBatchChunk - 1) / kBatchChunk);
    for (std::size_t worker = 0; worker < workers; ++worker) {
        jobs->schedule([reads] { reads->run(); });
    }
}

} // namespace haylen::physics3d
