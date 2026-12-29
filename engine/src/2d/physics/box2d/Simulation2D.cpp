#include "2d/physics/box2d/Simulation2D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <utility>

#include "2d/physics/box2d/BodyParts2D.hpp"
#include "2d/physics/box2d/CharacterMotion2D.hpp"
#include "2d/physics/box2d/Converter2D.hpp"
#include "2d/physics/box2d/DebugDraw2D.hpp"
#include "2d/physics/box2d/Joints2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::physics2d::box2d {

// Box2D steps a world without task callbacks on threads of its own, so a world of one thread gives none and Box2D steps it on the calling thread. The unset speeds of the settings take the values that Box2D chose.
Simulation2D::Simulation2D(const WorldSettings2D& value, core::JobSystem* jobs, int parallelBodies) : settings(value), parallelThreshold(parallelBodies) {
    const float scale = settings.pixelsPerMeter;
    b2WorldDef def = b2DefaultWorldDef();
    def.gravity = Converter2D::toMeters(settings.gravity, scale);
    def.enableContinuous = settings.continuous;
    def.enableSleep = settings.sleepEnabled;
    def.contactHertz = settings.contactHertz;
    def.contactDampingRatio = settings.contactDampingRatio;
    def.contactSpeed = settings.contactPushSpeed.value_or(def.contactSpeed * scale) / scale;
    def.maximumLinearSpeed = settings.maxLinearSpeed.value_or(def.maximumLinearSpeed * scale) / scale;
    def.restitutionThreshold = settings.restitutionThreshold.value_or(def.restitutionThreshold * scale) / scale;
    def.hitEventThreshold = settings.hitThreshold.value_or(def.hitEventThreshold * scale) / scale;
    settings.contactPushSpeed = def.contactSpeed * scale;
    settings.maxLinearSpeed = def.maximumLinearSpeed * scale;
    settings.restitutionThreshold = def.restitutionThreshold * scale;
    settings.hitThreshold = def.hitEventThreshold * scale;

    if (settings.threads > 1) {
        tasks = std::make_unique<StepTasks2D>(*jobs);
        def.workerCount = settings.threads;
        def.enqueueTask = &StepTasks2D::enqueue;
        def.finishTask = &StepTasks2D::finish;
        def.userTaskContext = tasks.get();
    }

    world = b2CreateWorld(&def);
    if (!b2World_IsValid(world)) {
        throw std::runtime_error("Too many physics worlds exist at once to create another one.");
    }

    const b2BodyDef groundDef = b2DefaultBodyDef();
    ground = b2CreateBody(world, &groundDef);

    b2World_SetPreSolveCallback(world, &ContactFilter2D::preSolve, &ContactFilter2D::preContinuous, this);
}

Simulation2D::~Simulation2D() {
    b2DestroyWorld(world);
}

void Simulation2D::step(float deltaSeconds) {
    prepareOneWayPlatforms(deltaSeconds);
    lastStep = deltaSeconds;
    if (tasks) {
        tasks->setParallel(b2World_GetAwakeBodyCount(world) >= parallelThreshold);
    }

    b2World_Step(world, deltaSeconds, settings.subSteps);
    breakJoints();
    collectSleepChanges();
}

void Simulation2D::prepareOneWayPlatforms(float deltaSeconds) {
    for (auto platform = oneWayShapes.begin(); platform != oneWayShapes.end();) {
        const b2ShapeId shape = b2LoadShapeId(platform->first);
        if (!b2Shape_IsValid(shape)) {
            platform = oneWayShapes.erase(platform);
            continue;
        }

        const b2Vec2 direction = b2RotateVector(b2Body_GetRotation(b2Shape_GetBody(shape)), {platform->second.direction.x, platform->second.direction.y});
        platform->second.worldDirection = {direction.x, direction.y};
        ++platform;
    }

    contactFilter.collectStanding(*this);
    std::erase_if(droppingBodies, [](const DroppingBody& dropping) { return dropping.seconds <= 0.0F || !b2Body_IsValid(b2LoadBodyId(dropping.body)); });

    for (DroppingBody& dropping : droppingBodies) {
        dropping.seconds -= deltaSeconds;
    }
}

void Simulation2D::breakJoints() {
    breaks.clear();
    const float scale = getScale();
    const b2JointEvents loaded = b2World_GetJointEvents(world);
    for (int index = 0; index < loaded.count; ++index) {
        const b2JointId joint = loaded.jointEvents[index].jointId;
        if (!b2Joint_IsValid(joint)) {
            continue;
        }

        const JointId id = b2StoreJointId(joint);
        const auto [first, second] = getJointBodies(id);
        breaks.push_back({.joint = id, .first = first, .second = second, .load = Joints2D::getLoad(joint, scale)});
        b2DestroyJoint(joint);
    }

    std::erase_if(targetJoints, [](std::uint64_t joint) { return !b2Joint_IsValid(b2LoadJointId(joint)); });
    std::erase_if(frictions, [](const Joints2D::Friction& friction) { return !b2Joint_IsValid(b2LoadJointId(friction.joint)); });
}

void Simulation2D::followEvents(BodyId id, const Body2D::Events& events, bool awake) {
    const auto persisting = std::ranges::lower_bound(persistingBodies, id);
    const bool persists = persisting != persistingBodies.end() && *persisting == id;
    if (events.persist && !persists) {
        persistingBodies.insert(persisting, id);
    } else if (!events.persist && persists) {
        persistingBodies.erase(persisting);
    }

    const auto watch = std::ranges::lower_bound(sleepWatches, id, {}, &SleepWatch::body);
    const bool watched = watch != sleepWatches.end() && watch->body == id;
    if (events.sleep && !watched) {
        sleepWatches.insert(watch, {.body = id, .awake = awake});
    } else if (!events.sleep && watched) {
        sleepWatches.erase(watch);
    }
}

void Simulation2D::unfollowEvents(BodyId id) {
    followEvents(id, {}, false);
    std::erase(wokenBodies, id);
    std::erase(sleepingBodies, id);
}

void Simulation2D::collectSleepChanges() {
    wokenBodies.clear();
    sleepingBodies.clear();
    for (SleepWatch& watch : sleepWatches) {
        const bool awake = b2Body_IsAwake(b2LoadBodyId(watch.body));
        if (awake != watch.awake) {
            (awake ? wokenBodies : sleepingBodies).push_back(watch.body);
            watch.awake = awake;
        }
    }
}

// Box2D tells only the contacts that began, so a contact continues when it touches and did not begin in the step. A contact of two bodies that report it is read from the first of them, and one of bodies that all rest is left out.
void Simulation2D::readPersists(std::vector<Contact>& contacts) const {
    if (persistingBodies.empty()) {
        return;
    }

    const b2ContactEvents events = b2World_GetContactEvents(world);
    std::vector<std::int32_t> begun;
    begun.reserve(static_cast<std::size_t>(events.beginCount));
    for (const b2ContactBeginTouchEvent& event : std::span(events.beginEvents, static_cast<std::size_t>(events.beginCount))) {
        begun.push_back(event.contactId.index1);
    }

    std::ranges::sort(begun);
    std::vector<b2ContactData> touching;
    for (const BodyId id : persistingBodies) {
        const b2BodyId body = b2LoadBodyId(id);
        touching.resize(static_cast<std::size_t>(b2Body_GetContactCapacity(body)));
        touching.resize(static_cast<std::size_t>(b2Body_GetContactData(body, touching.data(), static_cast<int>(touching.size()))));
        for (const b2ContactData& contact : touching) {
            const b2BodyId first = b2Shape_GetBody(contact.shapeIdA);
            const BodyId firstId = b2StoreBodyId(first);
            const BodyId other = firstId == id ? b2StoreBodyId(b2Shape_GetBody(contact.shapeIdB)) : firstId;
            const bool resting = !b2Body_IsAwake(body) && !b2Body_IsAwake(b2LoadBodyId(other));
            const bool read = other < id && std::ranges::binary_search(persistingBodies, other);
            if (resting || read || std::ranges::binary_search(begun, contact.contactId.index1)) {
                continue;
            }

            Contact continued = Converter2D::toContact(contact.shapeIdA, contact.shapeIdB);
            Converter2D::readManifold(continued, contact.manifold, first, getScale());
            contacts.push_back(continued);
        }
    }
}

void Simulation2D::readEvents(Event kind, std::vector<Contact>& contacts) const {
    contacts.clear();
    const float scale = getScale();
    switch (kind) {
    case Event::ContactBegin: {
        const b2ContactEvents events = b2World_GetContactEvents(world);
        for (const b2ContactBeginTouchEvent& event : std::span(events.beginEvents, static_cast<std::size_t>(events.beginCount))) {
            contacts.push_back(Converter2D::toSolvedContact(event.shapeIdA, event.shapeIdB, event.contactId, scale));
        }

        return;
    }
    case Event::ContactPersist:
        readPersists(contacts);
        return;
    case Event::ContactEnd: {
        const b2ContactEvents events = b2World_GetContactEvents(world);
        for (const b2ContactEndTouchEvent& event : std::span(events.endEvents, static_cast<std::size_t>(events.endCount))) {
            contacts.push_back(Converter2D::toContact(event.shapeIdA, event.shapeIdB));
        }

        return;
    }
    case Event::ContactHit: {
        // A hit whose contact ended within the step keeps the point and normal Box2D recorded for it.
        const b2ContactEvents events = b2World_GetContactEvents(world);
        for (const b2ContactHitEvent& event : std::span(events.hitEvents, static_cast<std::size_t>(events.hitCount))) {
            Contact hit = Converter2D::toSolvedContact(event.shapeIdA, event.shapeIdB, event.contactId, scale);
            if (hit.pointCount == 0) {
                hit.pointCount = 1;
                hit.points[0].point = Converter2D::toPixels(event.point, scale);
                hit.normal = {event.normal.x, event.normal.y};
            }

            hit.speed = event.approachSpeed * scale;
            contacts.push_back(hit);
        }

        return;
    }
    case Event::SensorBegin: {
        const b2SensorEvents events = b2World_GetSensorEvents(world);
        for (const b2SensorBeginTouchEvent& event : std::span(events.beginEvents, static_cast<std::size_t>(events.beginCount))) {
            contacts.push_back(Converter2D::toContact(event.sensorShapeId, event.visitorShapeId));
        }

        return;
    }
    case Event::SensorEnd: {
        const b2SensorEvents events = b2World_GetSensorEvents(world);
        for (const b2SensorEndTouchEvent& event : std::span(events.endEvents, static_cast<std::size_t>(events.endCount))) {
            contacts.push_back(Converter2D::toContact(event.sensorShapeId, event.visitorShapeId));
        }

        return;
    }
    case Event::BodyWake:
    case Event::BodySleep:
        for (const BodyId id : kind == Event::BodyWake ? wokenBodies : sleepingBodies) {
            contacts.push_back({.first = id});
        }

        return;
    }
}

void Simulation2D::readMoves(std::vector<Move>& moves) const {
    moves.clear();
    const float scale = getScale();
    const b2BodyEvents events = b2World_GetBodyEvents(world);
    for (const b2BodyMoveEvent& move : std::span(events.moveEvents, static_cast<std::size_t>(events.moveCount))) {
        moves.push_back({.body = b2StoreBodyId(move.bodyId), .transform = {.position = Converter2D::toPixels(move.transform.p, scale), .rotation = b2Rot_GetAngle(move.transform.q)}});
    }
}

void Simulation2D::setContactHandler(ContactHandler* value) {
    handler = value;
    updatePreSolve();
}

// Box2D asks for the callback only for the contacts of parts that turned it on, so a part that needs it neither for a platform nor for the handler costs the step nothing.
void Simulation2D::updatePreSolve() {
    for (const auto& [body, record] : bodyShapes) {
        for (const b2ShapeId part : BodyParts2D::read(body)) {
            b2Shape_EnablePreSolveEvents(part, needsPreSolve(oneWayShapes.contains(b2StoreShapeId(part))));
        }
    }
}

// Box2D turns sleep on or off only when it changes, and wakes every body when it turns it off.
void Simulation2D::configure(const WorldSettings2D& value) {
    settings.gravity = value.gravity;
    settings.subSteps = value.subSteps;
    settings.continuous = value.continuous;
    settings.sleepEnabled = value.sleepEnabled;
    settings.contactHertz = value.contactHertz;
    settings.contactDampingRatio = value.contactDampingRatio;
    settings.contactPushSpeed = value.contactPushSpeed.has_value() ? value.contactPushSpeed : settings.contactPushSpeed;
    settings.maxLinearSpeed = value.maxLinearSpeed.has_value() ? value.maxLinearSpeed : settings.maxLinearSpeed;
    settings.restitutionThreshold = value.restitutionThreshold.has_value() ? value.restitutionThreshold : settings.restitutionThreshold;
    settings.hitThreshold = value.hitThreshold.has_value() ? value.hitThreshold : settings.hitThreshold;

    const float scale = getScale();
    b2World_SetGravity(world, Converter2D::toMeters(settings.gravity, scale));
    b2World_EnableContinuous(world, settings.continuous);
    b2World_EnableSleeping(world, settings.sleepEnabled);
    b2World_SetContactTuning(world, settings.contactHertz, settings.contactDampingRatio, *settings.contactPushSpeed / scale);
    b2World_SetMaxLinearSpeed(world, *settings.maxLinearSpeed / scale);
    b2World_SetRestitutionThreshold(world, *settings.restitutionThreshold / scale);
    b2World_SetHitEventThreshold(world, *settings.hitThreshold / scale);
}

// Box2D wakes every sleeping island when sleeping turns off.
void Simulation2D::wakeAll() {
    if (b2World_IsSleepingEnabled(world)) {
        b2World_EnableSleeping(world, false);
        b2World_EnableSleeping(world, true);
    }
}

WorldStats2D Simulation2D::getStats() const {
    const b2Counters counters = b2World_GetCounters(world);
    // Box2D measures milliseconds.
    constexpr float kSeconds = 0.001F;
    const b2Profile profile = b2World_GetProfile(world);
    return {
        .bodies = counters.bodyCount - 1,
        .activeBodies = b2World_GetAwakeBodyCount(world),
        .shapes = counters.shapeCount,
        .contacts = counters.contactCount,
        .joints = counters.jointCount,
        .islands = counters.islandCount,
        .stepTime = profile.step * kSeconds,
        .collideTime = profile.collide * kSeconds,
        .solveTime = profile.solve * kSeconds,
        .continuousTime = profile.bullets * kSeconds,
        .sleepTime = profile.sleepIslands * kSeconds,
    };
}

std::size_t Simulation2D::getActiveBodyCount() const {
    return static_cast<std::size_t>(b2World_GetAwakeBodyCount(world));
}

void Simulation2D::debugDraw(const debug::DebugDrawClient& target) const {
    DebugDraw2D(target, getScale()).draw(world);
}

// The bodies go in the order of their ids with the time they still drop through one-way platforms, and each joint goes once with its second Box2D body, in the order that the body lists its joints.
std::uint64_t Simulation2D::computeStateHash() const {
    sortBodies();
    core::Fnv1a<std::uint64_t> hash;
    for (const BodyId body : hashedBodies) {
        const b2BodyId id = b2LoadBodyId(body);
        const b2Transform transform = b2Body_GetTransform(id);
        const HeldVelocity velocity = getVelocity(body);
        hash.mix(toLocalId(body));
        hash.mix(b2Body_IsAwake(id) ? 1U : 0U);
        for (const float value : {transform.p.x, transform.p.y, transform.q.c, transform.q.s, velocity.linear.x, velocity.linear.y, velocity.angular}) {
            hash.mix(std::bit_cast<std::uint32_t>(value));
        }

        const auto dropping = std::ranges::find(droppingBodies, body, &DroppingBody::body);
        hash.mix(dropping != droppingBodies.end() ? 1U : 0U);
        if (dropping != droppingBodies.end()) {
            hash.mix(std::bit_cast<std::uint32_t>(dropping->seconds));
        }

        readOwnJoints(id);
        for (const b2JointId joint : hashedJoints) {
            const b2Vec2 force = b2Joint_GetConstraintForce(joint);
            hash.mix(toLocalId(b2StoreJointId(joint)));
            hash.mix(b2Joint_IsEnabled(joint) ? 1U : 0U);
            for (const float value : {force.x, force.y, b2Joint_GetConstraintTorque(joint)}) {
                hash.mix(std::bit_cast<std::uint32_t>(value));
            }
        }
    }

    return hash.getValue();
}

void Simulation2D::sortBodies() const {
    collectBodies(hashedBodies);
}

void Simulation2D::collectBodies(std::vector<BodyId>& bodies) const {
    bodies.clear();
    for (const auto& [body, shape] : bodyShapes) {
        bodies.push_back(body);
    }

    std::ranges::sort(bodies);
}

void Simulation2D::readOwnJoints(b2BodyId body) const {
    hashedJoints.resize(static_cast<std::size_t>(b2Body_GetJointCount(body)));
    hashedJoints.resize(static_cast<std::size_t>(b2Body_GetJoints(body, hashedJoints.data(), static_cast<int>(hashedJoints.size()))));
    std::erase_if(hashedJoints, [body](b2JointId joint) { return !B2_ID_EQUALS(b2Joint_GetBodyB(joint), body); });
}

// The image of Box2D comes first, after its size, with every body, part, contact, joint, island and tree of the broad phase, and the simulation adds its settings, the length of the last step, the time left of the bodies that drop through one-way platforms, the velocities of the bodies that are not enabled, whether the bodies that report their sleep were awake, the parts of compounds and one-way platforms and the target joints.
void Simulation2D::saveState(std::vector<std::byte>& bytes) const {
    const std::size_t start = bytes.size() + sizeof(std::int32_t);
    const std::int32_t size = writeImage(bytes, start);
    std::memcpy(bytes.data() + start - sizeof(std::int32_t), &size, sizeof(std::int32_t));

    physics::StateBytes::write(bytes, settings);
    physics::StateBytes::write(bytes, lastStep);
    physics::StateBytes::write(bytes, static_cast<std::uint64_t>(droppingBodies.size()));
    for (const DroppingBody& dropping : droppingBodies) {
        physics::StateBytes::write(bytes, toLocalId(dropping.body));
        physics::StateBytes::write(bytes, dropping.seconds);
    }

    physics::StateBytes::write(bytes, static_cast<std::uint64_t>(heldVelocities.size()));
    for (const HeldVelocity& held : heldVelocities) {
        physics::StateBytes::write(bytes, toLocalId(held.body));
        physics::StateBytes::write(bytes, held.linear);
        physics::StateBytes::write(bytes, held.angular);
    }

    physics::StateBytes::write(bytes, static_cast<std::uint64_t>(sleepWatches.size()));
    for (const SleepWatch& watch : sleepWatches) {
        physics::StateBytes::write(bytes, toLocalId(watch.body));
        physics::StateBytes::write(bytes, watch.awake);
    }

    writeParts(bytes);
    savedJoints.clear();
    for (const JointId joint : targetJoints) {
        savedJoints.push_back(toLocalId(joint));
    }

    physics::StateBytes::writeList(bytes, std::span<const JointId>(savedJoints));
    savedFrictions.assign(frictions.begin(), frictions.end());
    for (Joints2D::Friction& friction : savedFrictions) {
        friction.joint = toLocalId(friction.joint);
    }

    physics::StateBytes::writeList(bytes, std::span<const Joints2D::Friction>(savedFrictions));
}

void Simulation2D::writeParts(std::vector<std::byte>& bytes) const {
    childParts.clear();
    for (const auto& [body, record] : bodyShapes) {
        if (!record.shape || record.shape->getKind() != CollisionShape2D::Kind::Compound) {
            continue;
        }

        readBodyParts(b2LoadBodyId(body));
        for (const b2ShapeId part : hashedParts) {
            childParts.push_back({.part = toLocalId(b2StoreShapeId(part)), .child = Converter2D::toChild(part).value_or(0)});
        }
    }

    platformParts.clear();
    for (const auto& [part, platform] : oneWayShapes) {
        platformParts.push_back({.part = toLocalId(part), .platform = platform});
    }

    physics::StateBytes::writeList(bytes, std::span<const ChildPart>(childParts));
    physics::StateBytes::writeList(bytes, std::span<const PlatformPart>(platformParts));
}

void Simulation2D::readBodyParts(b2BodyId body) const {
    hashedParts.resize(static_cast<std::size_t>(b2Body_GetShapeCount(body)));
    hashedParts.resize(static_cast<std::size_t>(b2Body_GetShapes(body, hashedParts.data(), static_cast<int>(hashedParts.size()))));
}

// The patch of the snapshots writes the image of Box2D into the bytes in place, so bytes that kept their memory from an earlier save take the image in one pass without allocating. An image that outgrew them is written again once they grew.
std::int32_t Simulation2D::writeImage(std::vector<std::byte>& bytes, std::size_t start) const {
    bytes.resize(std::max(bytes.capacity(), start));
    const auto write = [&] { return b2World_GetSnapshot(world, reinterpret_cast<std::uint8_t*>(bytes.data() + start), static_cast<int>(bytes.size() - start)); };
    const int size = write();
    if (static_cast<std::size_t>(size) > bytes.size() - start) {
        bytes.resize(start + static_cast<std::size_t>(size));
        write();
    }

    bytes.resize(start + static_cast<std::size_t>(size));
    return size;
}

// Box2D keeps the ids of its bodies, parts and joints through a restore, so the handles of the world and what the simulation keeps by id stay valid. The threads and the interpolation belong to the world that restores, which may differ from the one that saved.
bool Simulation2D::restoreState(std::span<const std::byte> bytes) {
    std::int32_t size = 0;
    if (!physics::StateBytes::read(bytes, size) || size <= 0 || bytes.size() < static_cast<std::size_t>(size)) {
        return false;
    }

    const std::span<const std::byte> image = bytes.first(static_cast<std::size_t>(size));
    bytes = bytes.subspan(static_cast<std::size_t>(size));
    WorldSettings2D saved;
    float step = 0.0F;
    if (!physics::StateBytes::read(bytes, saved) || !physics::StateBytes::read(bytes, step)) {
        return false;
    }

    if (!b2World_RestoreFromSnapshot(world, reinterpret_cast<const std::uint8_t*>(image.data()), size)) {
        return false;
    }

    saved.threads = settings.threads;
    saved.interpolate = settings.interpolate;
    settings = saved;
    lastStep = step;
    breaks.clear();
    wokenBodies.clear();
    sleepingBodies.clear();
    return readDroppingBodies(bytes) && readHeldVelocities(bytes) && readSleepWatches(bytes) && readParts(bytes) && readTargetJoints(bytes) && readFrictions(bytes) && bytes.empty();
}

// The patch of the contact listeners makes a change of the pre-solve flag of a part update its contacts again, so only a flag that differs from what the part needs changes, such as the one of a world with a contact handler that takes the state of one without.
bool Simulation2D::readParts(std::span<const std::byte>& bytes) {
    if (!physics::StateBytes::readList(bytes, childParts) || !physics::StateBytes::readList(bytes, platformParts)) {
        return false;
    }

    for (const auto& [part, child] : childParts) {
        b2Shape_SetUserData(b2LoadShapeId(toWorldId(part)), Converter2D::toUserData(child));
    }

    for (const auto& [part, platform] : platformParts) {
        oneWayShapes.insert_or_assign(toWorldId(part), platform);
    }

    // The map holds more only after a platform came since the save, so a restore that changes no platform keeps its memory.
    if (oneWayShapes.size() != platformParts.size()) {
        std::erase_if(oneWayShapes, [this](const auto& entry) { return std::ranges::find(platformParts, toLocalId(entry.first), &PlatformPart::part) == platformParts.end(); });
    }

    for (const auto& [body, record] : bodyShapes) {
        readBodyParts(b2LoadBodyId(body));
        for (const b2ShapeId part : hashedParts) {
            const bool preSolve = needsPreSolve(oneWayShapes.contains(b2StoreShapeId(part)));
            if (b2Shape_ArePreSolveEventsEnabled(part) != preSolve) {
                b2Shape_EnablePreSolveEvents(part, preSolve);
            }
        }
    }

    return true;
}

bool Simulation2D::readTargetJoints(std::span<const std::byte>& bytes) {
    if (!physics::StateBytes::readList(bytes, savedJoints)) {
        return false;
    }

    for (const JointId joint : savedJoints) {
        targetJoints.insert(toWorldId(joint));
    }

    if (targetJoints.size() != savedJoints.size()) {
        std::erase_if(targetJoints, [this](JointId joint) { return std::ranges::find(savedJoints, toLocalId(joint)) == savedJoints.end(); });
    }

    return true;
}

bool Simulation2D::readFrictions(std::span<const std::byte>& bytes) {
    if (!physics::StateBytes::readList(bytes, frictions)) {
        return false;
    }

    for (Joints2D::Friction& friction : frictions) {
        friction.joint = toWorldId(friction.joint);
    }

    return true;
}

bool Simulation2D::readDroppingBodies(std::span<const std::byte>& bytes) {
    std::uint64_t count = 0;
    if (!physics::StateBytes::read(bytes, count)) {
        return false;
    }

    droppingBodies.clear();
    for (std::uint64_t index = 0; index < count; ++index) {
        std::uint64_t body = 0;
        float seconds = 0.0F;
        if (!physics::StateBytes::read(bytes, body) || !physics::StateBytes::read(bytes, seconds)) {
            return false;
        }

        droppingBodies.push_back({.body = toWorldId(body), .seconds = seconds});
    }

    return true;
}

bool Simulation2D::readHeldVelocities(std::span<const std::byte>& bytes) {
    std::uint64_t count = 0;
    if (!physics::StateBytes::read(bytes, count)) {
        return false;
    }

    heldVelocities.clear();
    for (std::uint64_t index = 0; index < count; ++index) {
        HeldVelocity held;
        if (!physics::StateBytes::read(bytes, held.body) || !physics::StateBytes::read(bytes, held.linear) || !physics::StateBytes::read(bytes, held.angular)) {
            return false;
        }

        held.body = toWorldId(held.body);
        heldVelocities.push_back(held);
    }

    return true;
}

bool Simulation2D::readSleepWatches(std::span<const std::byte>& bytes) {
    std::uint64_t count = 0;
    if (!physics::StateBytes::read(bytes, count)) {
        return false;
    }

    sleepWatches.clear();
    for (std::uint64_t index = 0; index < count; ++index) {
        SleepWatch watch;
        if (!physics::StateBytes::read(bytes, watch.body) || !physics::StateBytes::read(bytes, watch.awake)) {
            return false;
        }

        watch.body = toWorldId(watch.body);
        sleepWatches.push_back(watch);
    }

    return true;
}

std::uint64_t Simulation2D::toWorldId(std::uint64_t local) const noexcept {
    return local | (static_cast<std::uint64_t>(world.index1 - 1U) << 16);
}

// The bodies go in the order of their ids, and each joint goes once with its second Box2D body, as in the state hash. The parts stay out, since the image of Box2D brings back the ones that each body had.
std::uint64_t Simulation2D::computeLayoutHash() const {
    sortBodies();
    core::Fnv1a<std::uint64_t> hash;
    hash.mix(std::bit_cast<std::uint32_t>(settings.pixelsPerMeter));
    for (const BodyId body : hashedBodies) {
        hash.mix(toLocalId(body));
        readOwnJoints(b2LoadBodyId(body));
        std::erase_if(hashedJoints, [this](b2JointId joint) { return isTargetJoint(b2StoreJointId(joint)); });
        hash.mix(static_cast<std::uint64_t>(hashedJoints.size()));
        for (const b2JointId joint : hashedJoints) {
            hash.mix(toLocalId(b2StoreJointId(joint)));
        }
    }

    return hash.getValue();
}

// A shape that the simulation cannot build at its scale leaves no body behind.
// The built-in backend reads no struct of a plugin, so it refuses the ones that their writers mark as required.
Simulation2D::BodyId Simulation2D::addBody(const Body2D::Options& options) {
    core::ContractChain::requireKnown(options.next, {}, Simulation2DClient::kName, "addBody");
    const float scale = getScale();
    b2BodyDef def = b2DefaultBodyDef();
    def.type = Converter2D::toBodyType(options.type);
    def.position = Converter2D::toMeters(options.position, scale);
    def.rotation = b2MakeRot(options.rotation);
    def.linearVelocity = Converter2D::toMeters(options.linearVelocity, scale);
    def.angularVelocity = options.angularVelocity;
    def.linearDamping = options.linearDamping;
    def.angularDamping = options.angularDamping;
    def.gravityScale = options.gravityScale;
    def.motionLocks = {.linearX = options.locks.x, .linearY = options.locks.y, .angularZ = options.locks.rotation};
    def.isBullet = options.bullet;
    def.safetyFactor = options.continuousThreshold;
    def.allowFastRotation = options.fastRotation;
    def.enableSleep = options.sleepEnabled;
    if (options.sleepVelocity) {
        def.sleepThreshold = *options.sleepVelocity / scale;
    }

    const BodyId id = b2StoreBodyId(b2CreateBody(world, &def));
    bodyShapes[id] = {.shape = options.shape, .material = options.material, .filter = options.filter, .sensor = options.sensor, .events = options.events};
    if (options.fastRotation) {
        fastBodies.insert(id);
    }

    try {
        BodyParts2D(*this, id).build();
    } catch (...) {
        removeBody(id);
        throw;
    }

    followEvents(id, options.events, false);
    return id;
}

void Simulation2D::removeBody(BodyId id) {
    b2DestroyBody(b2LoadBodyId(id));
    std::erase_if(droppingBodies, [id](const DroppingBody& dropping) { return dropping.body == id; });
    std::erase_if(heldVelocities, [id](const HeldVelocity& held) { return held.body == id; });
    fastBodies.erase(id);
    unfollowEvents(id);
    bodyShapes.erase(id);
}

bool Simulation2D::isBodyValid(BodyId id) const noexcept {
    return b2Body_IsValid(b2LoadBodyId(id));
}

// The index of a body in Box2D counts from 1 and names a slot that a later body takes once the body is gone.
std::size_t Simulation2D::getBodySlot(BodyId id) const noexcept {
    return static_cast<std::size_t>(b2LoadBodyId(id).index1 - 1);
}

Body2D::Type Simulation2D::getBodyType(BodyId id) const {
    switch (b2Body_GetType(b2LoadBodyId(id))) {
    case b2_staticBody:
        return Body2D::Type::Static;
    case b2_kinematicBody:
        return Body2D::Type::Kinematic;
    default:
        return Body2D::Type::Dynamic;
    }
}

void Simulation2D::setBodyType(BodyId id, Body2D::Type value) {
    const b2BodyId body = b2LoadBodyId(id);
    b2Body_SetType(body, Converter2D::toBodyType(value));
    if (b2Body_IsEnabled(body) || value != Body2D::Type::Static) {
        return;
    }

    if (const auto held = std::ranges::find(heldVelocities, id, &HeldVelocity::body); held != heldVelocities.end()) {
        *held = {.body = id};
    }
}

Body2D::Transform Simulation2D::getBodyTransform(BodyId id) const {
    const b2Transform transform = b2Body_GetTransform(b2LoadBodyId(id));
    return {.position = Converter2D::toPixels(transform.p, getScale()), .rotation = b2Rot_GetAngle(transform.q)};
}

// Box2D wakes nothing for a teleport. A body that the app places again where it stands changes nothing, so it sleeps on with the bodies around it.
void Simulation2D::setBodyTransform(BodyId id, const Body2D::Transform& value) {
    const b2BodyId body = b2LoadBodyId(id);
    const Body2D::Transform before = getBodyTransform(id);
    const bool moved = before.position != value.position || before.rotation != value.rotation;
    if (moved) {
        wakeAround(body);
    }

    b2Body_SetTransform(body, Converter2D::toMeters(value.position, getScale()), b2MakeRot(value.rotation));
    if (moved && b2Body_GetType(body) != b2_dynamicBody && b2Body_IsEnabled(body)) {
        static_cast<void>(b2World_OverlapAABB(world, b2Pos_zero, b2Body_ComputeBounds(body), {.categoryBits = Converter2D::kQueryBit, .maskBits = ~std::uint64_t{0}}, &wakePart, nullptr));
    }
}

// The bodies that rest on a dynamic body share its island and wake with it, while a static or a kinematic body joins no island, so what touches it or hangs from it wakes one by one.
void Simulation2D::wakeAround(b2BodyId body) {
    b2Body_SetAwake(body, true);
    if (b2Body_GetType(body) == b2_dynamicBody) {
        return;
    }

    b2Body_WakeTouching(body);
    wokenJoints.resize(static_cast<std::size_t>(b2Body_GetJointCount(body)));
    wokenJoints.resize(static_cast<std::size_t>(b2Body_GetJoints(body, wokenJoints.data(), static_cast<int>(wokenJoints.size()))));
    for (const b2JointId joint : wokenJoints) {
        b2Joint_WakeBodies(joint);
    }
}

bool Simulation2D::wakePart(b2ShapeId shape, void* /*context*/) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, false, [&] {
        b2Body_SetAwake(b2Shape_GetBody(shape), true);
        return true;
    });
    // clang-format on
}

// The velocities move the center of mass to where the target puts it, and a target the body already holds stops it.
void Simulation2D::moveBody(BodyId id, const Body2D::Transform& target, float seconds) {
    const b2BodyId body = b2LoadBodyId(id);
    const b2Transform current = b2Body_GetTransform(body);
    const b2Transform goal{Converter2D::toMeters(target.position, getScale()), b2MakeRot(target.rotation)};
    const b2Vec2 center = b2Body_GetLocalCenter(body);
    setLinearVelocity(id, b2MulSV(1.0F / seconds, b2Sub(b2TransformPoint(goal, center), b2TransformPoint(current, center))));

    if (!b2Body_GetMotionLocks(body).angularZ) {
        setAngularVelocity(id, b2RelativeAngle(current.q, goal.q) / seconds);
    }
}

math::Vec2 Simulation2D::getBodyVector(BodyId id, BodyVector which) const {
    const b2BodyId body = b2LoadBodyId(id);
    switch (which) {
    case BodyVector::LinearVelocity:
        return Converter2D::toPixels(getVelocity(id).linear, getScale());
    case BodyVector::WorldCenter:
        return Converter2D::toPixels(b2Body_GetWorldCenter(body), getScale());
    }

    return {};
}

void Simulation2D::setBodyLinearVelocity(BodyId id, math::Vec2 value) {
    setLinearVelocity(id, Converter2D::toMeters(value, getScale()));
}

// Box2D answers for an enabled body, so only the bodies that are not enabled search the velocities that the simulation holds for them.
Simulation2D::HeldVelocity Simulation2D::getVelocity(BodyId id) const {
    const b2BodyId body = b2LoadBodyId(id);
    if (b2Body_IsEnabled(body)) {
        return {.body = id, .linear = b2Body_GetLinearVelocity(body), .angular = b2Body_GetAngularVelocity(body)};
    }

    const auto held = std::ranges::find(heldVelocities, id, &HeldVelocity::body);
    return held != heldVelocities.end() ? *held : HeldVelocity{.body = id};
}

// Box2D ignores the velocity of a static body, so a static body that is not enabled holds none either.
void Simulation2D::setLinearVelocity(BodyId id, b2Vec2 value) {
    const b2BodyId body = b2LoadBodyId(id);
    if (b2Body_IsEnabled(body)) {
        b2Body_SetLinearVelocity(body, value);
        return;
    }

    if (const auto held = std::ranges::find(heldVelocities, id, &HeldVelocity::body); held != heldVelocities.end() && getBodyType(id) != Body2D::Type::Static) {
        held->linear = value;
    }
}

void Simulation2D::setAngularVelocity(BodyId id, float value) {
    const b2BodyId body = b2LoadBodyId(id);
    if (b2Body_IsEnabled(body)) {
        b2Body_SetAngularVelocity(body, value);
        return;
    }

    if (const auto held = std::ranges::find(heldVelocities, id, &HeldVelocity::body); held != heldVelocities.end() && getBodyType(id) != Body2D::Type::Static) {
        held->angular = value;
    }
}

void Simulation2D::enable(BodyId id) {
    const b2BodyId body = b2LoadBodyId(id);
    if (b2Body_IsEnabled(body)) {
        return;
    }

    const HeldVelocity held = getVelocity(id);
    std::erase_if(heldVelocities, [id](const HeldVelocity& each) { return each.body == id; });
    b2Body_Enable(body);
    b2Body_SetLinearVelocity(body, held.linear);
    b2Body_SetAngularVelocity(body, held.angular);
}

void Simulation2D::disable(BodyId id) {
    const b2BodyId body = b2LoadBodyId(id);
    if (!b2Body_IsEnabled(body)) {
        return;
    }

    heldVelocities.push_back(getVelocity(id));
    b2Body_Disable(body);
}

float Simulation2D::getBodyValue(BodyId id, BodyValue which) const {
    const b2BodyId body = b2LoadBodyId(id);
    switch (which) {
    case BodyValue::AngularVelocity:
        return getVelocity(id).angular;
    case BodyValue::LinearDamping:
        return b2Body_GetLinearDamping(body);
    case BodyValue::AngularDamping:
        return b2Body_GetAngularDamping(body);
    case BodyValue::GravityScale:
        return b2Body_GetGravityScale(body);
    case BodyValue::ContinuousThreshold:
        return b2Body_GetSafetyFactor(body);
    case BodyValue::SleepVelocity:
        return b2Body_GetSleepThreshold(body) * getScale();
    }

    return 0.0F;
}

void Simulation2D::setBodyValue(BodyId id, BodyValue which, float value) {
    const b2BodyId body = b2LoadBodyId(id);
    switch (which) {
    case BodyValue::AngularVelocity:
        setAngularVelocity(id, value);
        return;
    case BodyValue::LinearDamping:
        b2Body_SetLinearDamping(body, value);
        return;
    case BodyValue::AngularDamping:
        b2Body_SetAngularDamping(body, value);
        return;
    case BodyValue::GravityScale:
        b2Body_SetGravityScale(body, value);
        b2Body_SetAwake(body, true);
        return;
    case BodyValue::ContinuousThreshold:
        b2Body_SetSafetyFactor(body, value);
        return;
    case BodyValue::SleepVelocity:
        b2Body_SetSleepThreshold(body, value / getScale());
        return;
    }
}

bool Simulation2D::hasBodyFlag(BodyId id, BodyFlag which) const {
    const b2BodyId body = b2LoadBodyId(id);
    switch (which) {
    case BodyFlag::Bullet:
        return b2Body_IsBullet(body);
    case BodyFlag::Awake:
        return b2Body_IsAwake(body);
    case BodyFlag::SleepEnabled:
        return b2Body_IsSleepingEnabled(body);
    case BodyFlag::Enabled:
        return b2Body_IsEnabled(body);
    }

    return false;
}

void Simulation2D::setBodyFlag(BodyId id, BodyFlag which, bool value) {
    const b2BodyId body = b2LoadBodyId(id);
    switch (which) {
    case BodyFlag::Bullet:
        b2Body_SetBullet(body, value);
        return;
    case BodyFlag::Awake:
        b2Body_SetAwake(body, value);
        return;
    case BodyFlag::SleepEnabled:
        b2Body_EnableSleeping(body, value);
        return;
    case BodyFlag::Enabled:
        if (value) {
            enable(id);
        } else {
            disable(id);
        }

        return;
    }
}

Body2D::MotionLocks Simulation2D::getMotionLocks(BodyId id) const {
    const b2MotionLocks locks = b2Body_GetMotionLocks(b2LoadBodyId(id));
    return {.x = locks.linearX, .y = locks.linearY, .rotation = locks.angularZ};
}

void Simulation2D::setMotionLocks(BodyId id, const Body2D::MotionLocks& value) {
    const b2BodyId body = b2LoadBodyId(id);
    b2Body_SetMotionLocks(body, {.linearX = value.x, .linearY = value.y, .angularZ = value.rotation});
    b2Body_SetAwake(body, true);
}

Body2D::MassData Simulation2D::getMassData(BodyId id) const {
    const b2MassData data = b2Body_GetMassData(b2LoadBodyId(id));
    const float scale = getScale();
    return {.mass = data.mass, .center = Converter2D::toPixels(data.center, scale), .inertia = data.rotationalInertia * scale * scale};
}

void Simulation2D::setMassData(BodyId id, const Body2D::MassData& value) {
    const float scale = getScale();
    const b2BodyId body = b2LoadBodyId(id);
    b2Body_SetMassData(body, {.mass = value.mass, .center = Converter2D::toMeters(value.center, scale), .rotationalInertia = value.inertia / (scale * scale)});
    b2Body_SetAwake(body, true);
}

void Simulation2D::resetMass(BodyId id) {
    const b2BodyId body = b2LoadBodyId(id);
    b2Body_UpdateMassFromShapes(body);
    b2Body_SetAwake(body, true);
}

math::Vec2 Simulation2D::getVelocityAt(BodyId id, math::Vec2 point) const {
    const float scale = getScale();
    const HeldVelocity velocity = getVelocity(id);
    const b2Vec2 arm = b2Sub(Converter2D::toMeters(point, scale), b2Body_GetWorldCenter(b2LoadBodyId(id)));
    return Converter2D::toPixels(b2Add(velocity.linear, b2CrossSV(velocity.angular, arm)), scale);
}

void Simulation2D::pushBody(BodyId id, Push which, math::Vec2 value, std::optional<math::Vec2> point, bool wake) {
    const float scale = getScale();
    const b2BodyId body = b2LoadBodyId(id);
    const b2Vec2 push = Converter2D::toMeters(value, scale);
    if (which == Push::Force) {
        if (point) {
            b2Body_ApplyForce(body, push, Converter2D::toMeters(*point, scale), wake);
            return;
        }

        b2Body_ApplyForceToCenter(body, push, wake);
        return;
    }

    if (point) {
        b2Body_ApplyLinearImpulse(body, push, Converter2D::toMeters(*point, scale), wake);
        return;
    }

    b2Body_ApplyLinearImpulseToCenter(body, push, wake);
}

void Simulation2D::turnBody(BodyId id, Push which, float value, bool wake) {
    const float scale = getScale();
    const float turn = value / (scale * scale);
    if (which == Push::Force) {
        b2Body_ApplyTorque(b2LoadBodyId(id), turn, wake);
        return;
    }

    b2Body_ApplyAngularImpulse(b2LoadBodyId(id), turn, wake);
}

void Simulation2D::setDroppingThrough(BodyId id, float seconds) {
    const auto dropping = std::ranges::find(droppingBodies, id, &DroppingBody::body);
    if (dropping != droppingBodies.end()) {
        dropping->seconds = seconds;
    } else {
        droppingBodies.push_back({.body = id, .seconds = seconds});
    }

    b2Body_SetAwake(b2LoadBodyId(id), true);
}

// Box2D makes a part a sensor only when it creates it, so a new sensor flag builds the parts again as a new shape does, and the settings of the parts it has change in place.
// The same shape and density built again keep the mass of the body, which may be one set by hand. A shape that does not build leaves the parts, the mass and the contacts of the body as they were.
void Simulation2D::setBodyShape(BodyId id, const BodyShape& value) {
    BodyShape& record = bodyShapes.at(id);
    const bool rebuild = record.shape != value.shape || record.sensor != value.sensor;
    const bool keepsMass = record.shape == value.shape && record.material.density == value.material.density && b2Body_GetType(b2LoadBodyId(id)) == b2_dynamicBody;
    const Body2D::MassData mass = getMassData(id);
    BodyShape previous = std::exchange(record, value);
    if (!rebuild) {
        BodyParts2D(*this, id).update();
        if (record.material != previous.material) {
            wakeAround(b2LoadBodyId(id));
        }

        followEvents(id, value.events, b2Body_IsAwake(b2LoadBodyId(id)));
        return;
    }

    // A change of the shape alone keeps the part of a body of one part with its contacts.
    const bool alone = record.shape && record.material == previous.material && record.filter == previous.filter && record.sensor == previous.sensor && record.events == previous.events;
    if (alone && BodyParts2D(*this, id).reshape(*record.shape)) {
        b2Body_UpdateMassFromShapes(b2LoadBodyId(id));
        return;
    }

    try {
        BodyParts2D(*this, id).build();
    } catch (...) {
        record = std::move(previous);
        throw;
    }

    followEvents(id, value.events, b2Body_IsAwake(b2LoadBodyId(id)));
    if (keepsMass) {
        setMassData(id, mass);
    }
}

// The new parts take indices past every old one until all of them stand, so a child that does not build takes the others back out.
void Simulation2D::changeChildren(BodyId id, const std::shared_ptr<const CollisionShape2D>& compound, std::span<const std::uint32_t> removed, std::size_t added) {
    const std::vector<CollisionShape2D::Child>& children = std::get<CollisionShape2D::Compound>(compound->getGeometry()).children;
    const std::size_t kept = children.size() - added;
    const auto first = static_cast<std::uint32_t>(kept + removed.size());
    BodyParts2D parts(*this, id);
    try {
        for (std::size_t child = 0; child < added; ++child) {
            parts.buildChild(children[kept + child], first + static_cast<std::uint32_t>(child));
        }
    } catch (...) {
        parts.destroyFrom(first);
        throw;
    }

    if (!removed.empty()) {
        parts.remove(removed);
    }

    bodyShapes.at(id).shape = compound;
    b2Body_UpdateMassFromShapes(b2LoadBodyId(id));
}

void Simulation2D::collectOverlaps(BodyId id, std::vector<BodyId>& bodies) const {
    bodies.clear();
    std::vector<b2ShapeId> visitors;
    for (const b2ShapeId part : BodyParts2D::read(id)) {
        if (!b2Shape_IsSensor(part)) {
            continue;
        }

        visitors.resize(static_cast<std::size_t>(b2Shape_GetSensorCapacity(part)));
        visitors.resize(static_cast<std::size_t>(b2Shape_GetSensorData(part, visitors.data(), static_cast<int>(visitors.size()))));
        for (const b2ShapeId visitor : visitors) {
            const BodyId body = Converter2D::toBody(visitor);
            if (body != 0 && std::ranges::find(bodies, body) == bodies.end()) {
                bodies.push_back(body);
            }
        }
    }
}

math::Rect2D Simulation2D::getBodyBounds(BodyId id) const {
    return Converter2D::toRect(b2Body_ComputeBounds(b2LoadBodyId(id)), getScale());
}

// The manifold reads from the first part toward the second, and the contact reads from the part of the body.
void Simulation2D::readBodyContacts(BodyId id, std::vector<Contact>& contacts) const {
    contacts.clear();
    const b2BodyId body = b2LoadBodyId(id);
    std::vector<b2ContactData> data(static_cast<std::size_t>(b2Body_GetContactCapacity(body)));
    data.resize(static_cast<std::size_t>(b2Body_GetContactData(body, data.data(), static_cast<int>(data.size()))));
    for (const b2ContactData& contact : data) {
        if (contact.manifold.pointCount == 0) {
            continue;
        }

        const bool first = B2_ID_EQUALS(b2Shape_GetBody(contact.shapeIdA), body);
        Contact read = first ? Converter2D::toContact(contact.shapeIdA, contact.shapeIdB) : Converter2D::toContact(contact.shapeIdB, contact.shapeIdA);
        Converter2D::readManifold(read, contact.manifold, b2Shape_GetBody(contact.shapeIdA), getScale());
        if (!first) {
            read.normal = -read.normal;
        }

        contacts.push_back(read);
    }
}

bool Simulation2D::isTouching(BodyId id) const {
    b2ContactData contact{};
    return b2Body_GetContactData(b2LoadBodyId(id), &contact, 1) > 0;
}

std::vector<Body2D::Outline> Simulation2D::getBodyOutlines(BodyId id) const {
    return BodyParts2D::getOutlines(id, getScale());
}

void Simulation2D::readParts(BodyId id, Space space, std::vector<Part>& parts) const {
    parts.clear();
    for (const b2ShapeId part : BodyParts2D::read(id)) {
        parts.push_back(BodyParts2D::readPart(part, space, getScale()));
    }
}

bool Simulation2D::addPart(b2ShapeId shape, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, false, [&] {
        const PartSearch& search = *static_cast<PartSearch*>(context);
        search.parts->push_back(BodyParts2D::readPart(shape, search.space, search.scale));
        return true;
    });
    // clang-format on
}

// Every part holds the query bit in its mask, so a query of that category whose mask holds every category finds every part.
void Simulation2D::overlapParts(const math::Rect2D& rect, Space space, std::vector<Part>& parts) const {
    parts.clear();
    const float scale = getScale();
    PartSearch search{.parts = &parts, .space = space, .scale = scale};
    const b2AABB box{Converter2D::toMeters(rect.getMin(), scale), Converter2D::toMeters(rect.getMax(), scale)};
    const b2QueryFilter filter{.categoryBits = Converter2D::kQueryBit, .maskBits = ~std::uint64_t{0}};
    static_cast<void>(b2World_OverlapAABB(world, b2Pos_zero, box, filter, &addPart, &search));
}

void Simulation2D::applyWind(PartId id, math::Vec2 wind, float drag, float lift, bool wake) {
    b2Shape_ApplyWind(b2LoadShapeId(id), Converter2D::toMeters(wind, getScale()), drag, lift, wake);
}

std::optional<math::Vec2> Simulation2D::getClosestPoint(BodyId id, math::Vec2 point) const {
    const float scale = getScale();
    const b2Vec2 target = Converter2D::toMeters(point, scale);
    std::optional<b2Vec2> best;
    float bestDistance = 0.0F;
    for (const b2ShapeId part : BodyParts2D::read(id)) {
        if (b2Shape_IsSensor(part)) {
            continue;
        }

        if (b2Shape_TestPoint(part, target)) {
            return point;
        }

        const b2Vec2 closest = b2Shape_GetClosestPoint(part, target);
        const float distance = b2Distance(closest, target);
        if (!best || distance < bestDistance) {
            best = closest;
            bestDistance = distance;
        }
    }

    if (!best) {
        return std::nullopt;
    }

    return Converter2D::toPixels(*best, scale);
}

bool Simulation2D::isSolidPolygon(std::span<const math::Vec2> points) const {
    std::array<b2Vec2, B2_MAX_POLYGON_VERTICES> corners{};
    for (std::size_t index = 0; index < points.size(); ++index) {
        corners[index] = Converter2D::toMeters(points[index], getScale());
    }

    return b2ComputeHull(corners.data(), static_cast<int>(points.size())).count > 0;
}

math::Vec2 Simulation2D::toWorldPoint(BodyId id, math::Vec2 local) const {
    const float scale = getScale();
    return Converter2D::toPixels(b2Body_GetWorldPoint(b2LoadBodyId(id), Converter2D::toMeters(local, scale)), scale);
}

math::Vec2 Simulation2D::toLocalPoint(BodyId id, math::Vec2 point) const {
    const float scale = getScale();
    return Converter2D::toPixels(b2Body_GetLocalPoint(b2LoadBodyId(id), Converter2D::toMeters(point, scale)), scale);
}

math::Vec2 Simulation2D::toWorldVector(BodyId id, math::Vec2 local) const {
    const b2Vec2 turned = b2Body_GetWorldVector(b2LoadBodyId(id), {local.x, local.y});
    return {turned.x, turned.y};
}

Simulation2D::JointId Simulation2D::addJoint(Joint2D::Type type, BodyId first, std::optional<BodyId> second, const Joint2D::Options& options) {
    const JointId id = Joints2D::add(*this, type, first, second, options);
    if (!options.enabled) {
        setJointEnabled(id, false);
    }

    return id;
}

void Simulation2D::removeJoint(JointId id) {
    b2DestroyJoint(b2LoadJointId(id));
    targetJoints.erase(id);
    forgetFriction(id);
}

const Joints2D::Friction* Simulation2D::findFriction(std::uint64_t joint) const noexcept {
    const auto found = std::ranges::lower_bound(frictions, joint, {}, &Joints2D::Friction::joint);
    return found != frictions.end() && found->joint == joint ? &*found : nullptr;
}

void Simulation2D::keepFriction(const Joints2D::Friction& friction) {
    const auto place = std::ranges::lower_bound(frictions, friction.joint, {}, &Joints2D::Friction::joint);
    if (place != frictions.end() && place->joint == friction.joint) {
        *place = friction;
    } else {
        frictions.insert(place, friction);
    }
}

void Simulation2D::forgetFriction(std::uint64_t joint) {
    std::erase_if(frictions, [joint](const Joints2D::Friction& friction) { return friction.joint == joint; });
}

bool Simulation2D::isJointValid(JointId id) const noexcept {
    return b2Joint_IsValid(b2LoadJointId(id));
}

Joint2D::Type Simulation2D::getJointType(JointId id) const {
    return Joints2D::getType(*this, id);
}

// A joint to the world holds the ground as its first Box2D body and the body of the caller as its second, and a target joint holds its bodies the other way around.
std::pair<Simulation2D::BodyId, std::optional<Simulation2D::BodyId>> Simulation2D::getJointBodies(JointId id) const {
    const b2JointId joint = b2LoadJointId(id);
    const b2BodyId a = b2Joint_GetBodyA(joint);
    const b2BodyId b = b2Joint_GetBodyB(joint);
    if (B2_ID_EQUALS(a, ground)) {
        return {b2StoreBodyId(b), std::nullopt};
    }

    if (Joints2D::isReversed(*this, joint)) {
        return {b2StoreBodyId(b), b2StoreBodyId(a)};
    }

    return {b2StoreBodyId(a), b2StoreBodyId(b)};
}

bool Simulation2D::isJointEnabled(JointId id) const {
    return b2Joint_IsEnabled(b2LoadJointId(id));
}

// A filter joint holds nothing but its bodies apart from colliding, so they collide while it is off.
void Simulation2D::setJointEnabled(JointId id, bool value) {
    const b2JointId joint = b2LoadJointId(id);
    b2Joint_SetEnabled(joint, value);
    if (b2Joint_GetType(joint) == b2_filterJoint) {
        b2Joint_SetCollideConnected(joint, !value);
    }

    b2Joint_WakeBodies(joint);
}

void Simulation2D::collectBodyJoints(BodyId id, std::vector<JointId>& joints) const {
    joints.clear();
    const b2BodyId body = b2LoadBodyId(id);
    std::vector<b2JointId> found(static_cast<std::size_t>(b2Body_GetJointCount(body)));
    found.resize(static_cast<std::size_t>(b2Body_GetJoints(body, found.data(), static_cast<int>(found.size()))));
    for (const b2JointId joint : found) {
        joints.push_back(b2StoreJointId(joint));
    }
}

float Simulation2D::getJointValue(JointId id, JointValue which) const {
    return Joints2D::getValue(*this, id, which);
}

void Simulation2D::setJointValue(JointId id, JointValue which, float value) {
    Joints2D::setValue(*this, id, which, value);
}

math::Vec2 Simulation2D::getJointVector(JointId id, JointVector which) const {
    return Joints2D::getVector(*this, id, which);
}

void Simulation2D::setJointVector(JointId id, JointVector which, math::Vec2 value) {
    Joints2D::setVector(*this, id, which, value);
}

Joint2D::Load Simulation2D::getJointLoad(JointId id) const {
    return Joints2D::getLoad(b2LoadJointId(id), getScale());
}

Joint2D::Spring Simulation2D::getConstraintSpring(JointId id) const {
    Joint2D::Spring spring;
    b2Joint_GetConstraintTuning(b2LoadJointId(id), &spring.frequency, &spring.damping);
    return spring;
}

void Simulation2D::setConstraintSpring(JointId id, const Joint2D::Spring& value) {
    const b2JointId joint = b2LoadJointId(id);
    b2Joint_SetConstraintTuning(joint, value.frequency, value.damping);
    b2Joint_WakeBodies(joint);
}

Joint2D::Spring Simulation2D::getJointSpring(JointId id) const {
    return Joints2D::getSpring(*this, id);
}

void Simulation2D::setJointSpring(JointId id, const Joint2D::Spring& value) {
    Joints2D::setSpring(*this, id, value);
}

Joint2D::Motor Simulation2D::getJointMotor(JointId id) const {
    return Joints2D::getMotor(*this, id);
}

void Simulation2D::setJointMotor(JointId id, const Joint2D::Motor& value) {
    Joints2D::setMotor(*this, id, value);
}

void Simulation2D::setJointLimits(JointId id, float lower, float upper) {
    Joints2D::setLimits(*this, id, lower, upper);
}

void Simulation2D::setCharacterShape(BodyId id, std::shared_ptr<const CollisionShape2D> shape) {
    BodyShape& record = bodyShapes.at(id);
    record.shape = std::move(shape);
    static_cast<void>(BodyParts2D(*this, id).reshape(*record.shape));
}

std::unique_ptr<physics2d::CharacterMotion2D> Simulation2D::createCharacter(BodyId body, const Character2D::Options& options) {
    return std::make_unique<CharacterMotion2D>(*this, body, options);
}

std::optional<Simulation2D::Hit> Simulation2D::castRay(const math::Ray2D& ray, Collect collect, const QueryFilter& filter) const {
    return Queries2D::castRay(world, getScale(), ray, collect, filter);
}

void Simulation2D::castRayAll(const math::Ray2D& ray, const QueryFilter& filter, std::vector<Hit>& hits) const {
    Queries2D::castRayAll(world, getScale(), ray, filter, hits);
}

std::optional<Simulation2D::Hit> Simulation2D::castShape(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, Collect collect, const QueryFilter& filter) const {
    return queries.castShape(world, getScale(), shape, start, motion, collect, filter, nullptr);
}

void Simulation2D::castShapeAll(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const QueryFilter& filter, std::vector<Hit>& hits) const {
    static_cast<void>(queries.castShape(world, getScale(), shape, start, motion, Collect::Closest, filter, &hits));
}

void Simulation2D::overlapShape(const CollisionShape2D& shape, const Body2D::Transform& transform, const QueryFilter& filter, std::vector<BodyId>& bodies) const {
    queries.overlapShape(world, getScale(), shape, transform, filter, bodies);
}

void Simulation2D::queryPoint(math::Vec2 point, const QueryFilter& filter, std::vector<BodyId>& bodies) const {
    queries.queryPoint(world, getScale(), point, filter, bodies);
}

void Simulation2D::queryCircle(const math::Circle2D& circle, const QueryFilter& filter, std::vector<BodyId>& bodies) const {
    queries.queryCircle(world, getScale(), circle, filter, bodies);
}

void Simulation2D::queryRect(const math::Rect2D& rect, const QueryFilter& filter, std::vector<BodyId>& bodies) const {
    queries.queryRect(world, getScale(), rect, filter, bodies);
}

void Simulation2D::pick(math::Vec2 point, float radius, const QueryFilter& filter, std::vector<BodyId>& bodies) const {
    queries.pick(world, getScale(), point, radius, filter, bodies);
}

void Simulation2D::findBodies(math::Vec2 center, float reach, std::uint32_t mask, BodyId self, std::vector<Nearby>& found) const {
    Queries2D::findBodies(world, getScale(), center, reach, mask, self, found);
}

std::optional<Simulation2D::BodyId> Simulation2D::castLine(math::Vec2 from, math::Vec2 to, std::uint32_t mask, BodyId skipped, BodyId alsoSkipped) const {
    return Queries2D::castLine(world, getScale(), from, to, mask, skipped, alsoSkipped);
}

std::uint32_t Simulation2D::getBodyCategory(BodyId id) const {
    std::array<b2ShapeId, 1> shapes{};
    if (b2Body_GetShapes(b2LoadBodyId(id), shapes.data(), 1) == 0) {
        return 0;
    }

    return Converter2D::toCollisionFilter(b2Shape_GetFilter(shapes[0])).category;
}

} // namespace haylen::physics2d::box2d
