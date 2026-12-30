#include "haylen/3d/physics/PhysicsWorld3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/physics/ArticulationIslands3D.hpp"
#include "3d/physics/JointValidator3D.hpp"
#include "3d/physics/PortableState3D.hpp"
#include "3d/physics/QueryValidator3D.hpp"
#include "3d/physics/WorldSlots3D.hpp"
#include "haylen/3d/physics/Articulation3D.hpp"
#include "haylen/3d/physics/RigidCharacter3D.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/WorldHelper3D.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "physics/BatchReads.hpp"
#include "physics/StepScope.hpp"

namespace haylen::physics3d {

debug::ObjectCounter& PhysicsWorld3D::bodyCounter = *new debug::ObjectCounter("PhysicsBody3D", debug::ObjectCounter::Kind::Native);

void PhysicsWorld3D::describe(core::TypeBuilder<PhysicsWorld3D>& type) {
    const core::TypeDescriptor::Flags kept{.serialize = true, .inspect = true};
    type.name("PhysicsWorld3D");
    type.property<&PhysicsWorld3D::getGravity, &PhysicsWorld3D::setGravity>("gravity", {.flags = {.serialize = true, .animate = true, .inspect = true}, .unit = "meters per second squared"});
    type.property<&PhysicsWorld3D::getCollisionSteps, &PhysicsWorld3D::setCollisionSteps>("collisionSteps", {.flags = kept});
    type.property<&PhysicsWorld3D::getVelocitySteps, &PhysicsWorld3D::setVelocitySteps>("velocitySteps", {.flags = kept});
    type.property<&PhysicsWorld3D::getPositionSteps, &PhysicsWorld3D::setPositionSteps>("positionSteps", {.flags = kept});
    type.property<&PhysicsWorld3D::isSleepEnabled, &PhysicsWorld3D::setSleepEnabled>("sleepEnabled", {.flags = kept});
    type.property<&PhysicsWorld3D::getTimeBeforeSleep, &PhysicsWorld3D::setTimeBeforeSleep>("timeBeforeSleep", {.flags = kept, .unit = "seconds"});
    type.property<&PhysicsWorld3D::getSleepVelocity, &PhysicsWorld3D::setSleepVelocity>("sleepVelocity", {.flags = kept, .unit = "meters per second"});
    type.property<&PhysicsWorld3D::getSpeculativeContactDistance, &PhysicsWorld3D::setSpeculativeContactDistance>("speculativeContactDistance", {.flags = kept, .unit = "meters"});
    type.property<&PhysicsWorld3D::getPenetrationSlop, &PhysicsWorld3D::setPenetrationSlop>("penetrationSlop", {.flags = kept, .unit = "meters"});
    type.property<&PhysicsWorld3D::getRestitutionThreshold, &PhysicsWorld3D::setRestitutionThreshold>("restitutionThreshold", {.flags = kept, .unit = "meters per second"});
    type.property<&PhysicsWorld3D::getHitThreshold, &PhysicsWorld3D::setHitThreshold>("hitThreshold", {.flags = kept, .unit = "meters per second"});
    type.property<&PhysicsWorld3D::hasEnhancedInternalEdgeRemoval, &PhysicsWorld3D::setEnhancedInternalEdgeRemoval>("enhancedInternalEdgeRemoval", {.flags = kept});
    type.property<&PhysicsWorld3D::getBackendName>("backend", {.flags = {.inspect = true}});
}

void PhysicsWorld3D::checkStepTime(float deltaSeconds) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument("A step of a 3D physics world takes a time of zero seconds or more.");
    }
}

std::shared_ptr<Backend3D> PhysicsWorld3D::requireBackend(std::shared_ptr<Backend3D> source) {
    if (source == nullptr) {
        throw std::invalid_argument("A 3D physics world needs the backend that simulates it.");
    }

    return source;
}

// The slot of the world comes last, once the backend made the simulation, so a world that fails to start holds none.
PhysicsWorld3D::PhysicsWorld3D(const WorldSettings3D& initial, std::shared_ptr<Backend3D> source, core::JobSystem* jobSystem) : settings(initial), backend(requireBackend(std::move(source))), capabilities(backend->getCapabilities()), jobs(jobSystem) {
    settings.validate();
    if (settings.threads > 1 && jobSystem == nullptr) {
        throw std::invalid_argument("A 3D physics world that steps on more than one thread needs the job system of the engine.");
    }

    simulation = backend->createSimulation(settings, jobSystem);
    if (jobSystem != nullptr) {
        reads = std::make_unique<physics::BatchReads<RayBatch3D>>(*jobSystem);
    }

    activeBodies.reserve(static_cast<std::size_t>(settings.maxBodies));
    if (settings.interpolate) {
        motions.resize(static_cast<std::size_t>(settings.maxBodies));
        movedBodies.reserve(static_cast<std::size_t>(settings.maxBodies));
    }

    key = WorldSlots3D::acquire();
}

PhysicsWorld3D::~PhysicsWorld3D() {
    destroy();
}

// The helpers that hold parts of the simulation let go of them first, while the simulation still lives.
void PhysicsWorld3D::destroy() noexcept {
    if (simulation == nullptr || ending) {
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

    WorldSlots3D::release(key);
    key = 0;
    beforeHooks.clear();
    afterHooks.clear();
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

void PhysicsWorld3D::requireCapability(bool named, std::string_view lacks) const {
    if (!named) {
        core::ContractCapabilities::require(named, std::format("3D physics backend \"{}\"", getBackendName()), lacks);
    }
}

Simulation3D& PhysicsWorld3D::getSimulation() const {
    if (simulation == nullptr) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    return *simulation;
}

Body3D PhysicsWorld3D::addBody(const Body3D::Options& options) {
    Simulation3D& simulated = changeSimulation();
    options.validate(getBackendName());

    Body3D::Options resolved = options;
    resolved.rotation = options.rotation.getNormalized();
    resolved.enhancedInternalEdgeRemoval = options.enhancedInternalEdgeRemoval.value_or(settings.enhancedInternalEdgeRemoval);
    return adoptBody(simulated.addBody(resolved));
}

SoftBody3D PhysicsWorld3D::addSoftBody(const SoftBody3D::Options& options) {
    Simulation3D& simulated = changeSimulation();
    options.validate(getBackendName());

    SoftBody3D::Options resolved = options;
    resolved.rotation = options.rotation.getNormalized();
    const std::optional<Simulation3D::SoftBodyId> id = simulated.addSoftBody(resolved);
    if (!id) {
        throw std::length_error("The 3D physics world holds \"maxBodies\" bodies already, rigid and soft together. Raise \"maxBodies\" in the \"physics3d\" section of \"haylen.json\" or in the options of the world, or destroy bodies it no longer needs.");
    }

    return {this, key, *id};
}

void PhysicsWorld3D::querySoftBodies(const math::Box3D& box, std::vector<SoftBody3D>& softBodies, std::uint32_t mask) {
    getSimulation().collectSoftBodies(box, mask, softBodyIds);
    softBodies.clear();
    for (const Simulation3D::SoftBodyId id : softBodyIds) {
        softBodies.emplace_back(this, key, id);
    }
}

void PhysicsWorld3D::destroySoftBody(Simulation3D::SoftBodyId id) {
    changeSimulation().destroySoftBody(id);
    std::erase_if(softAttachments, [id](const SoftAttachment& each) { return each.softBody == id; });
}

// The vertex attaches where it stands now, in the space of the body.
void PhysicsWorld3D::attachSoftVertex(Simulation3D::SoftBodyId softBody, std::uint32_t vertex, const Body3D& body) {
    Simulation3D& simulated = changeSimulation();
    const std::size_t count = simulated.getSoftBodyShape(softBody)->getVertexCount();
    softVertices.resize(count * 3);
    simulated.readSoftBodyVertices(softBody, SoftBody3D::VertexData::Position, softVertices);

    const math::Vec3 point{softVertices[vertex * 3], softVertices[vertex * 3 + 1], softVertices[vertex * 3 + 2]};
    const Body3D::Transform transform = simulated.getBodyTransform(body.getId());
    const math::Vec3 local = transform.rotation.getInverse().rotate(point - transform.position);
    detachSoftVertex(softBody, vertex);
    simulated.setSoftBodyVertexPinned(softBody, vertex, true);
    softAttachments.push_back({.softBody = softBody, .vertex = vertex, .body = body.getId(), .local = local});
}

void PhysicsWorld3D::detachSoftVertex(Simulation3D::SoftBodyId softBody, std::uint32_t vertex) {
    const auto found = std::ranges::find_if(softAttachments, [softBody, vertex](const SoftAttachment& each) { return each.softBody == softBody && each.vertex == vertex; });
    if (found == softAttachments.end()) {
        return;
    }

    softAttachments.erase(found);
    simulation->setSoftBodyVertexPinned(softBody, vertex, true);
}

// The body moves its point at its velocity through the step, so the vertex reaches the point where the body carries it by the end of the step.
void PhysicsWorld3D::moveAttachedVertices(float deltaSeconds) {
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

        const Body3D::Transform transform = simulation->getBodyTransform(attachment.body);
        const math::Vec3 point = transform.position + transform.rotation.rotate(attachment.local);
        const bool moving = simulation->hasBodyFlag(attachment.body, Body3D::Flag::Enabled);
        const math::Vec3 velocity = moving ? simulation->getVelocityAt(attachment.body, point) : math::Vec3{};
        simulation->moveSoftBodyVertex(attachment.softBody, attachment.vertex, point + velocity * deltaSeconds, deltaSeconds);
        ++index;
    }
}

Body3D PhysicsWorld3D::adoptBody(std::optional<Simulation3D::BodyId> id) {
    if (!id) {
        throw std::length_error("The 3D physics world holds \"maxBodies\" bodies already. Raise \"maxBodies\" in the \"physics3d\" section of \"haylen.json\" or in the options of the world, or destroy bodies it no longer needs.");
    }

    restartMotion(*id);
    numberBody(*id);
    ++bodyCount;
    bodyCounter.add();
    return {this, key, *id};
}

void PhysicsWorld3D::forgetBody(Simulation3D::BodyId id) {
    destroyedBodies.push_back(id);
    --bodyCount;
    bodyCounter.remove();
}

void PhysicsWorld3D::restartMotion(Simulation3D::BodyId id) {
    if (!settings.interpolate) {
        return;
    }

    const Body3D::Transform placed = simulation->getBodyTransform(id);
    motions[simulation->getBodySlot(id)] = {.previous = placed, .current = placed};
}

void PhysicsWorld3D::restartMotions() {
    if (!settings.interpolate) {
        return;
    }

    simulation->collectBodies(transformIds);
    for (const Simulation3D::BodyId id : transformIds) {
        restartMotion(id);
    }
}

void PhysicsWorld3D::collectAwakeBodies(std::vector<Body3D>& bodies) {
    getSimulation().collectActiveBodies(activeBodies);
    bodies.clear();
    for (const Simulation3D::BodyId id : activeBodies) {
        bodies.push_back({this, key, id});
    }
}

std::uint64_t PhysicsWorld3D::getBodySerial(const Body3D& body) const {
    if (body.getWorldKey() != key || !body.isValid()) {
        throw std::invalid_argument("The serial of a body needs a live body of this world.");
    }

    return bodySerials[simulation->getBodySlot(body.getId())];
}

void PhysicsWorld3D::numberBody(Simulation3D::BodyId id) {
    const std::size_t slot = simulation->getBodySlot(id);
    if (slot >= bodySerials.size()) {
        bodySerials.resize(slot + 1);
    }

    bodySerials[slot] = ++lastSerial;
}

void PhysicsWorld3D::takeDestroyedBodies(std::vector<std::uint64_t>& ids) {
    ids.insert(ids.end(), destroyedBodies.begin(), destroyedBodies.end());
    destroyedBodies.clear();
}

void PhysicsWorld3D::checkLive() const {
    static_cast<void>(getSimulation());
}

Simulation3D& PhysicsWorld3D::changeSimulation() {
    Simulation3D& simulated = getSimulation();
    finishReads();
    return simulated;
}

void PhysicsWorld3D::finishReads() {
    if (reads) {
        reads->finish();
    }
}

// A hook before the step may start a batch of queries, so the step finishes the reads after the hooks. The articulations solve after every hook before the step, so the pushes that those hooks give the bodies that carry them reach their trees in the same step, and their islands go in the order they were made.
void PhysicsWorld3D::step(float deltaSeconds) {
    checkLive();
    checkStepTime(deltaSeconds);
    const physics::StepScope scope(stepping);
    beforeHooks.emit(deltaSeconds);
    if (simulation == nullptr) {
        return;
    }

    if (articulationIslands != nullptr) {
        articulationIslands->step(*this, articulations, deltaSeconds);
    }

    moveAttachedVertices(deltaSeconds);
    const Simulation3D::StepReport report = advance(deltaSeconds);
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

    afterHooks.emit(deltaSeconds);
}

Simulation3D::StepReport PhysicsWorld3D::advance(float deltaSeconds) {
    Simulation3D& simulated = changeSimulation();
    const physics::StepScope scope(advancing);
    return simulated.step(deltaSeconds);
}

void PhysicsWorld3D::checkJointBodies(Joint3D::Type type, const Body3D& first, const std::optional<Body3D>& second, const Joint3D::Options& options) const {
    const auto ours = [this](const Body3D& body) { return body.getWorldKey() == key && simulation->isBodyValid(body.getId()); };
    if (!ours(first) || (second && !ours(*second))) {
        throw std::invalid_argument("A 3D joint holds live bodies of its own world.");
    }

    if (second && *second == first) {
        throw std::invalid_argument("A 3D joint holds two different bodies, or one body and the world.");
    }

    const bool needsSecond = type == Joint3D::Type::Path || type == Joint3D::Type::Gear || type == Joint3D::Type::RackAndPinion || type == Joint3D::Type::Pulley;
    if (needsSecond && !second) {
        throw std::invalid_argument(std::format("A joint of the type \"{}\" needs a second body.", core::EnumNames<Joint3D::Type>::name(type)));
    }

    if (type != Joint3D::Type::Gear && type != Joint3D::Type::RackAndPinion) {
        return;
    }

    const Joint3D::Type secondType = type == Joint3D::Type::Gear ? Joint3D::Type::Hinge : Joint3D::Type::Slider;
    for (std::size_t index = 0; index < options.joints.size(); ++index) {
        const Joint3D& joint = options.joints[index];
        const Joint3D::Type expected = index == 0 ? Joint3D::Type::Hinge : secondType;
        if (joint.getWorldKey() != key || !simulation->isJointValid(joint.getId()) || simulation->getJointType(joint.getId()) != expected) {
            throw std::invalid_argument(std::format("A joint of the type \"{}\" takes as its joints {} of its own world.", core::EnumNames<Joint3D::Type>::name(type), type == Joint3D::Type::Gear ? "two live hinges" : "a live hinge and a live slider"));
        }
    }
}

Joint3D PhysicsWorld3D::addJoint(Joint3D::Type type, const Body3D& first, const std::optional<Body3D>& second, const Joint3D::Options& options) {
    Simulation3D& simulated = changeSimulation();
    checkJointBodies(type, first, second, options);
    JointValidator3D::checkOptions(type, options);

    const std::optional<Simulation3D::BodyId> secondId = second ? std::optional<Simulation3D::BodyId>(second->getId()) : std::nullopt;
    const Simulation3D::JointId id = simulated.addJoint(type, first.getId(), secondId, JointValidator3D::toExact(type, options));
    if (options.breakForce || options.breakTorque) {
        breakables.push_back({.id = id, .limits = {.force = options.breakForce, .torque = options.breakTorque}});
    }

    return {this, key, id};
}

void PhysicsWorld3D::removeJoint(Simulation3D::JointId id) {
    changeSimulation().removeJoint(id);
    std::erase_if(breakables, [id](const Breakable& each) { return each.id == id; });
}

PhysicsWorld3D::BreakLimits PhysicsWorld3D::getBreakLimits(Simulation3D::JointId id) const {
    const auto found = std::ranges::find_if(breakables, [id](const Breakable& each) { return each.id == id; });
    return found != breakables.end() ? found->limits : BreakLimits{};
}

void PhysicsWorld3D::setBreakLimits(Simulation3D::JointId id, const BreakLimits& limits) {
    std::erase_if(breakables, [id](const Breakable& each) { return each.id == id; });
    if (limits.force || limits.torque) {
        breakables.push_back({.id = id, .limits = limits});
    }
}

// A joint that its body took with it leaves the list here, and a joint loaded past a limit is removed and recorded once.
void PhysicsWorld3D::breakJoints() {
    jointBreaks.clear();
    for (std::size_t index = 0; index < breakables.size();) {
        const Breakable& breakable = breakables[index];
        if (!simulation->isJointValid(breakable.id)) {
            breakables[index] = breakables.back();
            breakables.pop_back();
            continue;
        }

        const Joint3D::Load load = simulation->getJointLoad(breakable.id);
        const bool forced = breakable.limits.force && load.force > *breakable.limits.force;
        const bool twisted = breakable.limits.torque && load.torque > *breakable.limits.torque;
        if (!forced && !twisted) {
            ++index;
            continue;
        }

        const auto [firstId, secondId] = simulation->getJointBodies(breakable.id);
        const std::optional<Body3D> second = secondId ? std::optional<Body3D>(Body3D{this, key, *secondId}) : std::nullopt;
        jointBreaks.push_back({.joint = {this, key, breakable.id}, .first = {this, key, firstId}, .second = second, .load = load});
        simulation->removeJoint(breakable.id);
        breakables[index] = breakables.back();
        breakables.pop_back();
    }
}

void PhysicsWorld3D::addHelper(WorldHelper3D& helper) {
    checkLive();
    if (std::ranges::find(helpers, &helper) == helpers.end()) {
        helpers.push_back(&helper);
    }
}

void PhysicsWorld3D::removeHelper(WorldHelper3D& helper) noexcept {
    std::erase(helpers, &helper);
}

core::Connection PhysicsWorld3D::addStepHook(StepPhase phase, StepHook hook, core::Lifetime owner) {
    checkLive();
    core::Signal<float>& hooks = phase == StepPhase::Before ? beforeHooks : afterHooks;
    return hooks.connect(std::move(hook), {.owner = std::move(owner)});
}

core::Connection PhysicsWorld3D::addDestroyHook(std::function<void()> hook, core::Lifetime owner) {
    checkLive();
    destroyHooksWait = true;
    return destroyHooks.connect(std::move(hook), {.once = true, .owner = std::move(owner)});
}

core::Connection PhysicsWorld3D::addOriginHook(OriginHook hook, core::Lifetime owner) {
    checkLive();
    return originHooks.connect(std::move(hook), {.owner = std::move(owner)});
}

void PhysicsWorld3D::shiftOrigin(math::Vec3 offset) {
    if (!offset.isFinite()) {
        throw std::invalid_argument("The offset of the origin of a 3D physics world must be a vector of three finite numbers.");
    }

    if (stepping) {
        throw std::logic_error("The origin of a 3D physics world cannot move inside a step of the world. Move it before or after the step.");
    }

    changeSimulation().shiftOrigin(offset);
    origin += math::DVec3::fromVec3(offset);
    if (reads) {
        reads->forEachWaiting([offset](RayBatch3D& batch) { batch.shift(offset); });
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

    originHooks.emit(offset);
}

// The simulation moves by floats, which hold a move of whole meters exactly up to thousands of kilometers, so a longer or a finer one takes a few moves until nothing is left.
void PhysicsWorld3D::setOrigin(math::DVec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The origin of a 3D physics world must be a point of three finite numbers.");
    }

    for (math::Vec3 offset = (value - origin).toVec3(); offset != math::Vec3{} && simulation != nullptr; offset = (value - origin).toVec3()) {
        shiftOrigin(offset);
    }

    origin = value;
}

// Every body that moved goes on from where the last step that moved it left it, or from where it was placed since then. A body that fell asleep in the step still moved in it, though the simulation lists it no more.
void PhysicsWorld3D::recordMotion() {
    ++motionStep;
    std::swap(movedBodies, activeBodies);
    simulation->collectActiveBodies(activeBodies);
    for (const Simulation3D::BodyId id : activeBodies) {
        recordMove(id);
    }

    for (const Simulation3D::BodyId id : movedBodies) {
        if (simulation->isBodyValid(id) && motions[simulation->getBodySlot(id)].step != motionStep) {
            recordMove(id);
        }
    }
}

void PhysicsWorld3D::recordMove(Simulation3D::BodyId id) {
    Motion& motion = motions[simulation->getBodySlot(id)];
    motion.previous = motion.current;
    motion.current = simulation->getBodyTransform(id);
    motion.step = motionStep;
}

Body3D::Transform PhysicsWorld3D::blendMotion(Simulation3D::BodyId id, float blend) const {
    const Motion& motion = motions[simulation->getBodySlot(id)];
    if (motion.step != motionStep) {
        return simulation->getBodyTransform(id);
    }

    return {.position = math::Vec3::lerp(motion.previous.position, motion.current.position, blend), .rotation = math::Quat::slerp(motion.previous.rotation, motion.current.rotation, blend)};
}

Body3D::Transform PhysicsWorld3D::getInterpolatedTransform(const Body3D& body, float blend) const {
    if (!settings.interpolate) {
        throw std::logic_error("Only a 3D physics world made with \"interpolate\" blends the transforms of its bodies.");
    }

    if (body.getWorldKey() != key || !body.isValid()) {
        throw std::invalid_argument("Body transforms need live bodies of this world.");
    }

    return blendMotion(body.getId(), std::clamp(blend, 0.0F, 1.0F));
}

void PhysicsWorld3D::checkTransforms(std::span<const Body3D> bodies, std::size_t valueCount) const {
    checkLive();
    if (valueCount < bodies.size() * kTransformFloats) {
        throw std::invalid_argument("Body transforms take seven floats for each body.");
    }

    for (const Body3D& body : bodies) {
        if (body.getWorldKey() != key || !simulation->isBodyValid(body.getId())) {
            throw std::invalid_argument("Body transforms need live bodies of this world.");
        }
    }
}

void PhysicsWorld3D::collectIds(std::span<const Body3D> bodies) const {
    transformIds.clear();
    for (const Body3D& body : bodies) {
        transformIds.push_back(body.getId());
    }
}

void PhysicsWorld3D::readTransforms(std::span<const Body3D> bodies, std::span<float> values, std::optional<float> blend) const {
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
        const Body3D::Transform transform = blendMotion(bodies[index].getId(), amount);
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
void PhysicsWorld3D::writeTransforms(std::span<const Body3D> bodies, std::span<const float> values) {
    checkTransforms(bodies, values.size());
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const std::span<const float> source = values.subspan(index * kTransformFloats, kTransformFloats);
        const math::Vec3 position{source[0], source[1], source[2]};
        const math::Quat rotation{source[3], source[4], source[5], source[6]};
        if (!Body3D::holdsPlace(position) || !std::isfinite(rotation.getLength()) || rotation.getLength() <= 0.0F) {
            throw std::invalid_argument("Body transforms take positions of finite numbers within a billion kilometers of the origin and rotations that are not zero.");
        }
    }

    collectIds(bodies);
    changeSimulation().writeBodyTransforms(transformIds, values.first(bodies.size() * kTransformFloats));
    for (const Simulation3D::BodyId id : transformIds) {
        restartMotion(id);
    }
}

// A full cache leaves contacts out of the step, so bodies may sink into each other, so each is a limit of the settings that the developer raises.
void PhysicsWorld3D::reportLimits(const Simulation3D::StepReport& report) {
    if (report.bodyPairsFull && !reported.bodyPairsFull) {
        reported.bodyPairsFull = true;
        core::Log::warning("A step of a 3D physics world found more pairs of touching bodies than \"maxBodyPairs\" holds, so it left contacts out. Raise \"maxBodyPairs\" in the \"physics3d\" section of \"haylen.json\" or in the options of the world.");
    }

    if (report.contactConstraintsFull && !reported.contactConstraintsFull) {
        reported.contactConstraintsFull = true;
        core::Log::warning("A step of a 3D physics world found more contacts than \"maxContactConstraints\" holds, so it left contacts out. Raise \"maxContactConstraints\" in the \"physics3d\" section of \"haylen.json\" or in the options of the world.");
    }
}

void PhysicsWorld3D::reconfigure(const WorldSettings3D& changed) {
    Simulation3D& simulated = changeSimulation();
    changed.validate();
    simulated.configure(changed);
    settings = changed;
}

void PhysicsWorld3D::setGravity(math::Vec3 value) {
    WorldSettings3D changed = settings;
    changed.gravity = value;
    reconfigure(changed);
}

void PhysicsWorld3D::setCollisionSteps(int value) {
    WorldSettings3D changed = settings;
    changed.collisionSteps = value;
    reconfigure(changed);
}

void PhysicsWorld3D::setVelocitySteps(int value) {
    WorldSettings3D changed = settings;
    changed.velocitySteps = value;
    reconfigure(changed);
}

void PhysicsWorld3D::setPositionSteps(int value) {
    WorldSettings3D changed = settings;
    changed.positionSteps = value;
    reconfigure(changed);
}

void PhysicsWorld3D::setSleepEnabled(bool value) {
    WorldSettings3D changed = settings;
    changed.sleepEnabled = value;
    reconfigure(changed);
}

void PhysicsWorld3D::setTimeBeforeSleep(float value) {
    WorldSettings3D changed = settings;
    changed.timeBeforeSleep = value;
    reconfigure(changed);
}

void PhysicsWorld3D::setSleepVelocity(float value) {
    WorldSettings3D changed = settings;
    changed.sleepVelocity = value;
    reconfigure(changed);
}

void PhysicsWorld3D::setSpeculativeContactDistance(float value) {
    WorldSettings3D changed = settings;
    changed.speculativeContactDistance = value;
    reconfigure(changed);
}

void PhysicsWorld3D::setPenetrationSlop(float value) {
    WorldSettings3D changed = settings;
    changed.penetrationSlop = value;
    reconfigure(changed);
}

void PhysicsWorld3D::setRestitutionThreshold(float value) {
    WorldSettings3D changed = settings;
    changed.restitutionThreshold = value;
    reconfigure(changed);
}

void PhysicsWorld3D::setHitThreshold(float value) {
    WorldSettings3D changed = settings;
    changed.hitThreshold = value;
    reconfigure(changed);
}

WorldStats3D PhysicsWorld3D::getStats() const {
    return getSimulation().getStats();
}

void PhysicsWorld3D::debugDraw(const debug::DebugDrawClient& target) const {
    if (isDestroyed()) {
        return;
    }

    getSimulation().debugDraw(target);
}

// A helper that advances nothing of its own mixes nothing, so a world without the others keeps the hash of its simulation.
std::uint64_t PhysicsWorld3D::computeStateHash() const {
    core::Fnv1a<std::uint64_t> hash(getSimulation().computeStateHash());
    for (const WorldHelper3D* helper : helpers) {
        helper->hashState(hash);
    }

    return hash.getValue();
}

std::uint64_t PhysicsWorld3D::computeLayoutHash() const {
    core::Fnv1a<std::uint64_t> hash(getSimulation().computeLayoutHash());
    hash.mix(static_cast<std::uint64_t>(helpers.size()));
    for (const WorldHelper3D* helper : helpers) {
        helper->hashLayout(hash);
    }

    return hash.getValue();
}

void PhysicsWorld3D::findGrounds() {
    for (const RigidCharacter3D* character : rigidCharacters) {
        character->motion->findGround();
    }
}

void PhysicsWorld3D::save(WorldState3D& state) const {
    checkLive();
    state.saved = false;
    state.layout = computeLayoutHash();
    state.simulation.clear();
    simulation->saveState(state.simulation);
    state.values.clear();
    state.objects.clear();

    WorldState3D::Writer writer(state);
    writer.write(origin);
    writer.write(settings);
    writer.write(lastStep);
    writer.writeList(std::span<const Breakable>(breakables));
    writer.writeList(std::span<const SoftAttachment>(softAttachments));
    writer.writeList(std::span<const ContactRules3D::IgnoredCategories>(contactRules.ignoredCategories));
    writer.writeList(std::span<const ContactRules3D::IgnoredGroups>(contactRules.ignoredGroups));
    writer.writeList(std::span<const ContactRules3D::Material>(contactRules.materials));
    collectShapedBodies();
    for (const Simulation3D::BodyId id : transformIds) {
        writer.share(simulation->getBodyShape(id));
    }

    for (const WorldHelper3D* helper : helpers) {
        helper->saveState(writer);
    }

    state.saved = true;
}

// What helpers keep in the world moves to the origin of the state with the bodies first. The shapes of the bodies and the characters come before the state of the simulation, which holds the place, the mass and the contacts that the bodies had with them.
void PhysicsWorld3D::restore(const WorldState3D& state) {
    checkLive();
    if (!state.isSaved()) {
        throw std::invalid_argument("No 3D physics world saved into this state. Save it with \"save\" before restoring it.");
    }

    if (state.layout != computeLayoutHash()) {
        throw std::invalid_argument("The state of the 3D physics world was saved from a world that holds other bodies, soft bodies or joints, or other characters, vehicles, boats, articulations, ragdolls, chains, grabbers or force fields. Restore it into a world that holds the same ones, made in the same order.");
    }

    finishReads();
    WorldState3D::Reader reader(state);
    if (!restoreSettings(reader) || !restoreShapes(reader) || !restoreHelpers(reader) || !reader.isAtEnd() || !simulation->restoreState(state.simulation)) {
        throw std::logic_error("Haylen hit an internal error while it restored the state of a 3D physics world. Please report it.");
    }

    updateContactHandler();
    restartMotions();
    jointBreaks.clear();
    collectEvents();
}

// The limits, the threads and the interpolation belong to the world that restores, which keeps them for its whole life and may differ in them from the one that saved.
bool PhysicsWorld3D::restoreSettings(WorldState3D::Reader& reader) {
    math::DVec3 savedOrigin;
    WorldSettings3D saved;
    if (!reader.read(savedOrigin) || !reader.read(saved)) {
        return false;
    }

    setOrigin(savedOrigin);
    saved.maxBodies = settings.maxBodies;
    saved.maxBodyPairs = settings.maxBodyPairs;
    saved.maxContactConstraints = settings.maxContactConstraints;
    saved.threads = settings.threads;
    saved.interpolate = settings.interpolate;
    simulation->configure(saved);
    settings = saved;
    return reader.read(lastStep) && reader.readList(breakables) && reader.readList(softAttachments) && reader.readList(contactRules.ignoredCategories) && reader.readList(contactRules.ignoredGroups) && reader.readList(contactRules.materials);
}

bool PhysicsWorld3D::restoreShapes(WorldState3D::Reader& reader) {
    collectShapedBodies();
    for (const Simulation3D::BodyId id : transformIds) {
        std::shared_ptr<const CollisionShape3D> shape;
        if (!reader.take(shape)) {
            return false;
        }

        if (shape != simulation->getBodyShape(id)) {
            simulation->setBodyShape(id, shape, std::nullopt);
        }
    }

    return true;
}

bool PhysicsWorld3D::restoreHelpers(WorldState3D::Reader& reader) {
    return std::ranges::all_of(helpers, [&reader](WorldHelper3D* helper) { return helper->restoreState(reader); });
}

// A character gives its body the shape itself.
void PhysicsWorld3D::collectShapedBodies() const {
    simulation->collectBodies(transformIds);
    std::erase_if(transformIds, [this](Simulation3D::BodyId id) { return simulation->getBodyOwner(id) == Simulation3D::BodyOwner::Character; });
}

void PhysicsWorld3D::encode(std::vector<std::byte>& bytes) const {
    checkLive();
    PortableState3D::save(*this, bytes);
}

void PhysicsWorld3D::decode(std::span<const std::byte> bytes) {
    checkLive();
    PortableState3D::restore(*this, bytes);
    restartMotions();
    jointBreaks.clear();
    findGrounds();
}

ContactEvent3D PhysicsWorld3D::makeContact(const Simulation3D::Event& event) {
    return {.first = {this, key, event.first}, .second = {this, key, event.second}, .normal = event.normal, .speed = event.speed, .tangentImpulse = event.tangentImpulse, .points = event.points, .pointCount = event.pointCount};
}

void PhysicsWorld3D::collectEvents() {
    contactBegins.clear();
    contactPersists.clear();
    contactEnds.clear();
    contactHits.clear();
    sensorBegins.clear();
    sensorEnds.clear();
    wokenBodies.clear();
    sleepingBodies.clear();
    for (const Simulation3D::Event& event : simulation->getEvents()) {
        switch (event.kind) {
        case Simulation3D::Event::Kind::ContactBegin:
            contactBegins.push_back(makeContact(event));
            break;
        case Simulation3D::Event::Kind::ContactPersist:
            contactPersists.push_back(makeContact(event));
            break;
        case Simulation3D::Event::Kind::ContactEnd:
            contactEnds.push_back(makeContact(event));
            break;
        case Simulation3D::Event::Kind::Hit:
            contactHits.push_back(makeContact(event));
            break;
        case Simulation3D::Event::Kind::SensorBegin:
            sensorBegins.push_back({.sensor = {this, key, event.first}, .visitor = {this, key, event.second}});
            break;
        case Simulation3D::Event::Kind::SensorEnd:
            sensorEnds.push_back({.sensor = {this, key, event.first}, .visitor = {this, key, event.second}});
            break;
        case Simulation3D::Event::Kind::Wake:
            wokenBodies.push_back({this, key, event.first});
            break;
        case Simulation3D::Event::Kind::Sleep:
            sleepingBodies.push_back({this, key, event.first});
            break;
        }
    }
}

void PhysicsWorld3D::addContactListener(ContactListener3D& listener) {
    checkLive();
    requireCapability(capabilities.contactFilter, Simulation3DClient::kWithoutContactFilter);
    if (std::ranges::find(listeners, &listener) == listeners.end()) {
        listeners.push_back(&listener);
    }

    updateContactHandler();
}

void PhysicsWorld3D::removeContactListener(ContactListener3D& listener) {
    if (std::erase(listeners, &listener) > 0 && !isDestroyed()) {
        updateContactHandler();
    }
}

void PhysicsWorld3D::setContactRules(ContactRules3D value) {
    checkLive();
    value.validate();
    requireCapability(capabilities.contactFilter || value.empty(), Simulation3DClient::kWithoutContactFilter);
    contactRules = std::move(value);
    updateContactHandler();
}

// The simulation asks the bridge only while the world holds listeners or rules.
void PhysicsWorld3D::updateContactHandler() {
    const bool needed = !listeners.empty() || !contactRules.empty();
    changeSimulation().setContactHandler(needed ? &bridge : nullptr);
}

// The rules decide before the listeners, so a listener never hears a pair that the rules keep apart.
bool PhysicsWorld3D::ListenerBridge::validate(Simulation3D::BodyId first, Simulation3D::BodyId second) {
    const Simulation3D& simulated = world.getSimulation();
    if (world.contactRules.ignores(simulated.getBodyFilter(first), simulated.getBodyFilter(second))) {
        return false;
    }

    const Body3D firstBody{&world, world.key, first};
    const Body3D secondBody{&world, world.key, second};
    return std::ranges::all_of(world.listeners, [&](ContactListener3D* listener) { return listener->validate(firstBody, secondBody); });
}

void PhysicsWorld3D::ListenerBridge::adjust(const Simulation3D::Event& contact, ContactListener3D::Settings& material) {
    const Simulation3D& simulated = world.getSimulation();
    world.contactRules.adjust(simulated.getBodyFilter(contact.first), simulated.getBodyFilter(contact.second), material);
    if (world.listeners.empty()) {
        return;
    }

    const ContactEvent3D event = world.makeContact(contact);
    for (ContactListener3D* listener : world.listeners) {
        listener->adjust(event, material);
    }
}

Simulation3D::QueryFilter PhysicsWorld3D::resolveFilter(const PhysicsQueryFilter3D& filter) {
    ignoredIds.clear();
    for (const Body3D& body : filter.ignore) {
        if (body.getWorldKey() != key || !simulation->isBodyValid(body.getId())) {
            throw std::invalid_argument("The bodies that a 3D physics query ignores must be live bodies of its world.");
        }

        ignoredIds.push_back(body.getId());
    }

    return {.mask = filter.mask, .sensors = filter.sensors, .ignored = ignoredIds};
}

// No body lies past the bounds of every body, so a ray reaches no farther than the far side of those bounds, which also gives a ray without end a length.
std::optional<float> PhysicsWorld3D::reachOf(const math::Ray3D& ray, const math::Box3D& bounds) {
    if (ray.length <= 0.0F || bounds.isEmpty()) {
        return std::nullopt;
    }

    const float farSide = (bounds.getCenter() - ray.origin).getLength() + bounds.getHalfExtents().getLength();
    return std::min(ray.length, farSide);
}

RaycastHit3D PhysicsWorld3D::makeHit(const Simulation3D::Hit& hit, float castLength, float reach) {
    const float distance = hit.fraction * reach;
    const float fraction = std::isinf(castLength) ? 0.0F : distance / castLength;
    return {.hit = {.point = hit.point, .normal = hit.normal, .distance = distance, .fraction = fraction}, .body = {this, key, hit.body}, .shape = hit.child};
}

std::optional<RaycastHit3D> PhysicsWorld3D::castRay(const math::Ray3D& ray, Simulation3D::Collect collect, const PhysicsQueryFilter3D& filter) {
    const Simulation3D& simulated = getSimulation();
    QueryValidator3D::checkRay(ray);
    const Simulation3D::QueryFilter resolved = resolveFilter(filter);
    const std::optional<float> reach = reachOf(ray, simulated.getBounds());
    if (!reach) {
        return std::nullopt;
    }

    const std::optional<Simulation3D::Hit> hit = simulated.castRay({.origin = ray.origin, .direction = ray.direction, .length = *reach}, collect, resolved);
    if (!hit) {
        return std::nullopt;
    }

    return makeHit(*hit, ray.length, *reach);
}

std::optional<RaycastHit3D> PhysicsWorld3D::raycast(const math::Ray3D& ray, const PhysicsQueryFilter3D& filter) {
    return castRay(ray, Simulation3D::Collect::Closest, filter);
}

std::optional<RaycastHit3D> PhysicsWorld3D::raycastAny(const math::Ray3D& ray, const PhysicsQueryFilter3D& filter) {
    return castRay(ray, Simulation3D::Collect::Any, filter);
}

void PhysicsWorld3D::raycastAll(const math::Ray3D& ray, std::vector<RaycastHit3D>& hits, const PhysicsQueryFilter3D& filter) {
    const Simulation3D& simulated = getSimulation();
    QueryValidator3D::checkRay(ray);
    const Simulation3D::QueryFilter resolved = resolveFilter(filter);
    hits.clear();
    const std::optional<float> reach = reachOf(ray, simulated.getBounds());
    if (!reach) {
        return;
    }

    simulated.castRayAll({.origin = ray.origin, .direction = ray.direction, .length = *reach}, resolved, queryHits);
    for (const Simulation3D::Hit& hit : queryHits) {
        hits.push_back(makeHit(hit, ray.length, *reach));
    }
}

void PhysicsWorld3D::checkShapeQuery(const CollisionShape3D& shape, const Body3D::Transform& transform) const {
    checkLive();
    QueryValidator3D::checkShape(shape, getBackendName());
    QueryValidator3D::checkTransform(transform);
}

std::optional<RaycastHit3D> PhysicsWorld3D::castShape(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, Simulation3D::Collect collect, const PhysicsQueryFilter3D& filter) {
    checkShapeQuery(shape, start);
    QueryValidator3D::checkMotion(motion);
    const Simulation3D::QueryFilter resolved = resolveFilter(filter);
    const float length = motion.getLength();
    if (length <= 0.0F) {
        return std::nullopt;
    }

    const std::optional<Simulation3D::Hit> hit = simulation->castShape(shape, {.position = start.position, .rotation = start.rotation.getNormalized()}, motion, collect, resolved);
    if (!hit) {
        return std::nullopt;
    }

    return makeHit(*hit, length, length);
}

std::optional<RaycastHit3D> PhysicsWorld3D::castShape(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, const PhysicsQueryFilter3D& filter) {
    return castShape(shape, start, motion, Simulation3D::Collect::Closest, filter);
}

std::optional<RaycastHit3D> PhysicsWorld3D::castShapeAny(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, const PhysicsQueryFilter3D& filter) {
    return castShape(shape, start, motion, Simulation3D::Collect::Any, filter);
}

void PhysicsWorld3D::castShapeAll(const CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, std::vector<RaycastHit3D>& hits, const PhysicsQueryFilter3D& filter) {
    checkShapeQuery(shape, start);
    QueryValidator3D::checkMotion(motion);
    const Simulation3D::QueryFilter resolved = resolveFilter(filter);
    hits.clear();
    const float length = motion.getLength();
    if (length <= 0.0F) {
        return;
    }

    simulation->castShapeAll(shape, {.position = start.position, .rotation = start.rotation.getNormalized()}, motion, resolved, queryHits);
    for (const Simulation3D::Hit& hit : queryHits) {
        hits.push_back(makeHit(hit, length, length));
    }
}

void PhysicsWorld3D::collideShape(const CollisionShape3D& shape, const Body3D::Transform& transform, std::vector<ShapeHit3D>& hits, const PhysicsQueryFilter3D& filter) {
    checkShapeQuery(shape, transform);
    const Simulation3D::QueryFilter resolved = resolveFilter(filter);
    simulation->collideShape(shape, {.position = transform.position, .rotation = transform.rotation.getNormalized()}, resolved, queryHits);
    hits.clear();
    for (const Simulation3D::Hit& hit : queryHits) {
        hits.push_back({.body = {this, key, hit.body}, .point = hit.point, .normal = hit.normal, .depth = hit.depth, .shape = hit.child});
    }
}

void PhysicsWorld3D::collideContacts(const CollisionShape3D& shape, const Body3D::Transform& transform, std::vector<ShapeHit3D>& hits, const PhysicsQueryFilter3D& filter) {
    checkShapeQuery(shape, transform);
    const Simulation3D::QueryFilter resolved = resolveFilter(filter);
    simulation->collideContacts(shape, {.position = transform.position, .rotation = transform.rotation.getNormalized()}, resolved, queryHits);
    hits.clear();
    for (const Simulation3D::Hit& hit : queryHits) {
        hits.push_back({.body = {this, key, hit.body}, .point = hit.point, .normal = hit.normal, .depth = hit.depth, .shape = hit.child});
    }
}

void PhysicsWorld3D::takeBodies(std::vector<Body3D>& bodies) {
    bodies.clear();
    for (const Simulation3D::BodyId id : queryBodies) {
        bodies.push_back({this, key, id});
    }
}

void PhysicsWorld3D::overlapShape(const CollisionShape3D& shape, const Body3D::Transform& transform, std::vector<Body3D>& bodies, const PhysicsQueryFilter3D& filter) {
    checkShapeQuery(shape, transform);
    const Simulation3D::QueryFilter resolved = resolveFilter(filter);
    simulation->collideShape(shape, {.position = transform.position, .rotation = transform.rotation.getNormalized()}, resolved, queryHits);
    queryBodies.clear();
    for (const Simulation3D::Hit& hit : queryHits) {
        queryBodies.push_back(hit.body);
    }

    std::ranges::sort(queryBodies);
    const auto repeated = std::ranges::unique(queryBodies);
    queryBodies.erase(repeated.begin(), repeated.end());
    takeBodies(bodies);
}

void PhysicsWorld3D::queryPoint(math::Vec3 point, std::vector<Body3D>& bodies, const PhysicsQueryFilter3D& filter) {
    const Simulation3D& simulated = getSimulation();
    QueryValidator3D::checkPoint("point", point);
    simulated.queryPoint(point, resolveFilter(filter), queryBodies);
    takeBodies(bodies);
}

// A sphere without a radius is a point, which the shape of a sphere cannot be.
void PhysicsWorld3D::querySphere(const math::Sphere3D& sphere, std::vector<Body3D>& bodies, const PhysicsQueryFilter3D& filter) {
    const Simulation3D& simulated = getSimulation();
    QueryValidator3D::checkSphere(sphere);
    const Simulation3D::QueryFilter resolved = resolveFilter(filter);
    if (sphere.radius > 0.0F) {
        simulated.querySphere(sphere, resolved, queryBodies);
    } else {
        simulated.queryPoint(sphere.center, resolved, queryBodies);
    }

    takeBodies(bodies);
}

void PhysicsWorld3D::queryBox(const math::Box3D& box, std::vector<Body3D>& bodies, const PhysicsQueryFilter3D& filter) {
    const Simulation3D& simulated = getSimulation();
    QueryValidator3D::checkBox(box);
    simulated.queryBox(box, resolveFilter(filter), queryBodies);
    takeBodies(bodies);
}

math::Box3D PhysicsWorld3D::prepareBatch(const RayBatch3D& batch) const {
    const Simulation3D& simulated = getSimulation();
    batch.requireIdle();
    for (const math::Ray3D& ray : batch.rays) {
        QueryValidator3D::checkRay(ray);
    }

    return simulated.getBounds();
}

void PhysicsWorld3D::castBatchRays(RayBatch3D& batch, std::size_t begin, std::size_t end, const Simulation3D::QueryFilter& filter, const math::Box3D& bounds) {
    for (std::size_t index = begin; index < end; ++index) {
        const math::Ray3D& ray = batch.rays[index];
        std::optional<RaycastHit3D>& result = batch.hits[index];
        result.reset();
        const std::optional<float> reach = reachOf(ray, bounds);
        if (!reach) {
            continue;
        }

        const std::optional<Simulation3D::Hit> hit = simulation->castRay({.origin = ray.origin, .direction = ray.direction, .length = *reach}, Simulation3D::Collect::Closest, filter);
        if (hit) {
            result = makeHit(*hit, ray.length, *reach);
        }
    }
}

void PhysicsWorld3D::raycastBatch(RayBatch3D& batch, const PhysicsQueryFilter3D& filter) {
    const math::Box3D bounds = prepareBatch(batch);
    const Simulation3D::QueryFilter resolved = resolveFilter(filter);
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
void PhysicsWorld3D::raycastBatchAsync(const std::shared_ptr<RayBatch3D>& batch, const PhysicsQueryFilter3D& filter, std::function<void()> completion, core::Lifetime owner) {
    if (!reads) {
        throw std::logic_error("A 3D physics world casts a ray batch in the background only with the job system of the engine.");
    }

    const math::Box3D bounds = prepareBatch(*batch);
    const Simulation3D::QueryFilter resolved = resolveFilter(filter);
    auto ignored = std::make_shared<const std::vector<Simulation3D::BodyId>>(resolved.ignored.begin(), resolved.ignored.end());
    const Simulation3D::QueryFilter owned{.mask = resolved.mask, .sensors = resolved.sensors, .ignored = *ignored};
    // clang-format off
    physics::BatchReads<RayBatch3D>::Chunk chunk = [this, ignored = std::move(ignored), owned, bounds](RayBatch3D& rays, std::size_t begin, std::size_t end) {
        castBatchRays(rays, begin, end, owned, bounds);
    };
    // clang-format on
    reads->add(batch, kBatchChunk, std::move(chunk), std::move(completion), std::move(owner));
}

} // namespace haylen::physics3d
