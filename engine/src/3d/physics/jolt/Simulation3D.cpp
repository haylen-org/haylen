#include "3d/physics/jolt/Simulation3D.hpp"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Body/BodyLockInterface.h>
#include <Jolt/Physics/Body/BodyPair.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Constraints/ContactConstraintManager.h>
#include <Jolt/Physics/Constraints/PulleyConstraint.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <variant>

#include "3d/physics/jolt/BodyEvents3D.hpp"
#include "3d/physics/jolt/BodySettings3D.hpp"
#include "3d/physics/jolt/CollisionShape3D.hpp"
#include "3d/physics/jolt/Converter3D.hpp"
#include "3d/physics/jolt/DebugRenderer3D.hpp"
#include "3d/physics/jolt/DynamicCharacter3D.hpp"
#include "3d/physics/jolt/Materials3D.hpp"
#include "3d/physics/jolt/StateHasher3D.hpp"
#include "3d/physics/jolt/StateReader3D.hpp"
#include "3d/physics/jolt/StateWriter3D.hpp"
#include "3d/physics/jolt/TrackedConstraint3D.hpp"
#include "3d/physics/jolt/VirtualCharacter3D.hpp"
#include "3d/physics/jolt/WheeledConstraint3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/core/ContractChain.hpp"

namespace haylen::physics3d::jolt {

// Jolt picks the number of mutexes of the bodies itself when it receives none.
Simulation3D::Simulation3D(const WorldSettings3D& settings, core::JobSystem* jobSystem) : allocator(getStepMemory(settings)), jobs(std::make_shared<StepJobs3D>(jobSystem, settings.threads)), velocities(static_cast<JPH::uint>(settings.maxBodies)), recorder(contacts, velocities, static_cast<JPH::uint>(settings.maxBodies)) {
    const auto maxBodies = static_cast<JPH::uint>(settings.maxBodies);
    const auto maxBodyPairs = static_cast<JPH::uint>(settings.maxBodyPairs);
    const auto maxContactConstraints = static_cast<JPH::uint>(settings.maxContactConstraints);
    system.Init(maxBodies, 0, maxBodyPairs, maxContactConstraints, layers.getBroadPhaseLayers(), layers.getBroadPhaseFilter(), layers.getPairFilter());
    Materials3D::install(system);
    system.SetContactListener(&recorder);
    system.SetBodyActivationListener(&recorder);
    system.AddStepListener(&velocities);
    configure(settings);
}

Simulation3D::~Simulation3D() = default;

std::size_t Simulation3D::getStepMemory(const WorldSettings3D& settings) {
    const auto contacts = static_cast<std::size_t>(settings.maxContactConstraints);
    const auto bodies = static_cast<std::size_t>(settings.maxBodies);
    const auto pairs = static_cast<std::size_t>(JPH::PhysicsSettings().mMaxInFlightBodyPairs);
    const std::size_t contactBytes = contacts * (JPH::ContactConstraintManager::cMaxConstraintSize + kContactBytes);
    return contactBytes + pairs * sizeof(JPH::BodyPair) + bodies * kBodyBytes + kMegabyte;
}

void Simulation3D::configure(const WorldSettings3D& settings) {
    JPH::PhysicsSettings tuning = system.GetPhysicsSettings();
    tuning.mNumVelocitySteps = static_cast<JPH::uint>(settings.velocitySteps);
    tuning.mNumPositionSteps = static_cast<JPH::uint>(settings.positionSteps);
    tuning.mAllowSleeping = settings.sleepEnabled;
    tuning.mTimeBeforeSleep = settings.timeBeforeSleep;
    tuning.mPointVelocitySleepThreshold = settings.sleepVelocity;
    tuning.mSpeculativeContactDistance = settings.speculativeContactDistance;
    tuning.mPenetrationSlop = settings.penetrationSlop;
    tuning.mMinVelocityForRestitution = settings.restitutionThreshold;
    system.SetPhysicsSettings(tuning);
    system.SetGravity(Converter3D::toJolt(settings.gravity));
    recorder.setHitThreshold(settings.hitThreshold);
    collisionSteps = settings.collisionSteps;
}

Simulation3D::StepReport Simulation3D::step(float deltaSeconds) {
    const bool parallel = system.GetNumActiveBodies(JPH::EBodyType::RigidBody) >= kParallelBodies || softBodies.countActiveVertices() >= kParallelSoftVertices;
    jobs->setParallel(parallel, collisionSteps);
    stepThreads = jobs->GetMaxConcurrency();

    subStep = deltaSeconds / static_cast<float>(collisionSteps);
    const auto start = std::chrono::steady_clock::now();
    recorder.beginStep();
    joints.beginStep(deltaSeconds);
    const JPH::EPhysicsUpdateError errors = system.Update(deltaSeconds, collisionSteps, &allocator, jobs.get());
    joints.endStep();
    recorder.endStep(system);
    allocator.fit();
    stepMilliseconds = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();

    const auto has = [errors](JPH::EPhysicsUpdateError error) { return (errors & error) != JPH::EPhysicsUpdateError::None; };
    return {
        .bodyPairsFull = has(JPH::EPhysicsUpdateError::BodyPairCacheFull),
        .contactConstraintsFull = has(JPH::EPhysicsUpdateError::ManifoldCacheFull) || has(JPH::EPhysicsUpdateError::ContactConstraintsFull),
    };
}

std::span<const Simulation3D::Event> Simulation3D::getEvents() const noexcept {
    return recorder.getEvents();
}

void Simulation3D::setContactHandler(ContactHandler* handler) {
    recorder.setHandler(handler);
}

WorldStats3D Simulation3D::getStats() const {
    return {
        .bodies = static_cast<int>(system.GetNumBodies() - softBodies.getCount()),
        .softBodies = static_cast<int>(softBodies.getCount()),
        .activeBodies = static_cast<int>(system.GetNumActiveBodies(JPH::EBodyType::RigidBody) + system.GetNumActiveBodies(JPH::EBodyType::SoftBody)),
        .stepThreads = stepThreads,
        .stepMilliseconds = stepMilliseconds,
        .temporaryMemory = allocator.getSize(),
        .temporaryMemoryPeak = allocator.getPeak(),
    };
}

std::uint64_t Simulation3D::computeStateHash() const {
    StateHasher3D hasher;
    system.SaveState(hasher);
    return hasher.getHash();
}

// Jolt saves what its steps advance alone, and only for the bodies in the simulation, so the settings of every body and joint come first.
void Simulation3D::saveState(std::vector<std::byte>& bytes) const {
    StateWriter3D writer(bytes);
    writer.Write(subStep);
    system.GetBodies(layoutBodies);
    for (const JPH::BodyID& id : layoutBodies) {
        const BodyId place = Converter3D::fromJoltBody(id);
        const JPH::Body& body = getBody(place);
        writer.Write(body.IsInBroadPhase());
        if (body.IsSoftBody()) {
            softBodies.saveSettings(place, writer);
        } else {
            writer.Write(BodySettings3D::of(body));
            writer.Write(getBodyFilter(place));
            writer.Write(getRecord(place).given);
        }

        if (!body.IsInBroadPhase()) {
            body.SaveState(writer);
        }
    }

    joints.saveSettings(writer);
    system.SaveState(writer);
    recorder.saveState(writer);
    for (const VirtualCharacter3D* character : virtualCharacters) {
        character->saveState(writer);
    }

    for (const DynamicCharacter3D* character : dynamicCharacters) {
        character->saveState(writer);
    }
}

// The bytes are those that a world of the same layout saved, so a part that Jolt, the recorder or a character cannot read, or bytes left after the last part, mean a defect of the engine.
bool Simulation3D::restoreState(std::span<const std::byte> bytes) {
    StateReader3D reader(bytes);
    reader.Read(subStep);
    system.GetBodies(layoutBodies);
    for (const JPH::BodyID& id : layoutBodies) {
        restoreBody(id, reader);
    }

    joints.restoreSettings(reader);
    if (!system.RestoreState(reader)) {
        return false;
    }

    recorder.restoreState(reader);
    for (VirtualCharacter3D* character : virtualCharacters) {
        character->restoreState(reader);
    }

    for (DynamicCharacter3D* character : dynamicCharacters) {
        character->restoreState(reader);
    }

    return !reader.IsFailed() && reader.IsEOF();
}

// Jolt wakes a body that the state holds awake wherever it is, so every body enters or leaves the simulation as the state had it first. One outside it is never awake and stands in no broad phase that a restore through the system would tell, so it reads its own state.
void Simulation3D::restoreBody(const JPH::BodyID& id, StateReader3D& reader) {
    const BodyId place = Converter3D::fromJoltBody(id);
    JPH::Body& body = getBody(place);
    bool enabled = false;
    reader.Read(enabled);
    if (!enabled && body.IsInBroadPhase()) {
        system.GetBodyInterfaceNoLock().RemoveBody(id);
    }

    if (body.IsSoftBody()) {
        softBodies.restoreSettings(place, reader);
    } else {
        restoreSettings(body, reader);
    }

    if (enabled && !body.IsInBroadPhase()) {
        system.GetBodyInterfaceNoLock().AddBody(id, JPH::EActivation::DontActivate);
    }

    if (!enabled) {
        body.RestoreState(reader);
    }
}

// The world gave the body its shape back, which a center of mass that the app set wraps again, so the state of the system places the body around the center that it had.
void Simulation3D::restoreSettings(JPH::Body& body, StateReader3D& reader) {
    BodySettings3D settings;
    CollisionFilter3D filter;
    const BodyId id = Converter3D::fromJoltBody(body.GetID());
    Record& record = getRecord(id);
    const std::optional<math::Vec3> center = record.given.centerOfMass;
    reader.Read(settings);
    reader.Read(filter);
    reader.Read(record.given);

    JPH::BodyInterface& bodies = system.GetBodyInterfaceNoLock();
    bodies.SetMotionType(body.GetID(), settings.type, JPH::EActivation::DontActivate);
    bodies.SetMotionQuality(body.GetID(), settings.quality);
    if (record.given.centerOfMass != center) {
        bodies.SetShape(body.GetID(), getJoltShape(record), false, JPH::EActivation::DontActivate);
    }

    JPH::MotionProperties& motion = *body.GetMotionPropertiesUnchecked();
    if (motion.GetAllowedDOFs() != settings.axes) {
        motion.SetMassProperties(settings.axes, getMass(record.given, *body.GetShape()));
    }

    settings.applyTo(body);
    applyLayer(id, filter);
    if (settings.contactCacheInvalid) {
        bodies.InvalidateContactCache(body.GetID());
    } else {
        bodies.ValidateContactCache(body.GetID());
    }
}

std::uint64_t Simulation3D::computeLayoutHash() const {
    StateHasher3D hasher;
    system.GetBodies(layoutBodies);
    for (const JPH::BodyID& id : layoutBodies) {
        const JPH::Body& body = getBody(Converter3D::fromJoltBody(id));
        hasher.Write(id.GetIndexAndSequenceNumber());
        hasher.Write(body.GetBodyType());
        if (body.IsSoftBody()) {
            softBodies.hashLayout(Converter3D::fromJoltBody(id), hasher);
        }
    }

    joints.hashLayout(hasher);
    hasher.Write(static_cast<JPH::uint64>(system.GetConstraints().size()));
    hasher.Write(static_cast<JPH::uint64>(virtualCharacters.size()));
    hasher.Write(static_cast<JPH::uint64>(dynamicCharacters.size()));
    return hasher.getHash();
}

// Jolt draws every shape as the edges of its triangles, so a virtual character draws through its inner body, which Jolt moves with it.
void Simulation3D::drawDebug(const debug::DebugDrawClient& target) {
    JPH::BodyManager::DrawSettings settings;
    settings.mDrawShape = true;
    settings.mDrawShapeWireframe = true;
    settings.mDrawShapeColor = JPH::BodyManager::EShapeColor::SleepColor;
    settings.mDrawSoftBodyEdgeConstraints = true;

    DebugRenderer3D& renderer = DebugRenderer3D::get();
    renderer.begin(target);
    system.DrawBodies(settings, &renderer);
    system.DrawConstraints(&renderer);
    system.DrawConstraintLimits(&renderer);
    renderer.end();
}

// The joints of a body and the world keep their point in the world in the space of the fixed body of Jolt, whose id is the invalid one, so moving that body by the offset moves those points, while a pulley keeps its fixed points in the world and a wheel the point where it met the ground. A character moves after the bodies, so it finds its contacts among the bodies where they now stand.
void Simulation3D::shiftOrigin(math::Vec3 offset) {
    const JPH::Vec3 shift = Converter3D::toJolt(offset);
    JPH::BodyInterface& bodies = system.GetBodyInterfaceNoLock();
    system.GetBodies(layoutBodies);
    for (const JPH::BodyID& id : layoutBodies) {
        bodies.SetPosition(id, bodies.GetPosition(id) - shift, JPH::EActivation::DontActivate);
    }

    for (const JPH::Ref<JPH::Constraint>& constraint : system.GetConstraints()) {
        constraint->NotifyShapeChanged(JPH::BodyID(), shift);
        if (constraint->GetSubType() == JPH::EConstraintSubType::Pulley) {
            auto& pulley = static_cast<JPH::PulleyConstraint&>(*constraint);
            pulley.SetFixedPositions(pulley.GetFixedPosition1() - shift, pulley.GetFixedPosition2() - shift);
        }

        if (constraint->GetSubType() == JPH::EConstraintSubType::Vehicle) {
            for (JPH::Wheel* wheel : static_cast<JPH::VehicleConstraint&>(*constraint).GetWheels()) {
                if (wheel->HasContact()) {
                    wheel->SetContactPosition(wheel->GetContactPosition() - shift);
                }
            }
        }
    }

    for (VirtualCharacter3D* character : virtualCharacters) {
        const Body3D::Transform place = character->getTransform();
        character->setTransform({.position = place.position - offset, .rotation = place.rotation});
    }

    system.OptimizeBroadPhase();
}

void Simulation3D::joinCharacter(VirtualCharacter3D& character) {
    virtualCharacters.push_back(&character);
}

void Simulation3D::leaveCharacter(VirtualCharacter3D& character) {
    std::erase(virtualCharacters, &character);
}

void Simulation3D::joinCharacter(DynamicCharacter3D& character) {
    dynamicCharacters.push_back(&character);
}

void Simulation3D::leaveCharacter(DynamicCharacter3D& character) {
    std::erase(dynamicCharacters, &character);
}

JPH::EMotionType Simulation3D::toJolt(Body3D::Type value) noexcept {
    switch (value) {
    case Body3D::Type::Static:
        return JPH::EMotionType::Static;
    case Body3D::Type::Kinematic:
        return JPH::EMotionType::Kinematic;
    case Body3D::Type::Dynamic:
        break;
    }

    return JPH::EMotionType::Dynamic;
}

JPH::EAllowedDOFs Simulation3D::toJolt(const Body3D::MotionLocks& value) noexcept {
    const std::array<std::pair<bool, JPH::EAllowedDOFs>, 6> axes{{
        {value.x, JPH::EAllowedDOFs::TranslationX},
        {value.y, JPH::EAllowedDOFs::TranslationY},
        {value.z, JPH::EAllowedDOFs::TranslationZ},
        {value.rotationX, JPH::EAllowedDOFs::RotationX},
        {value.rotationY, JPH::EAllowedDOFs::RotationY},
        {value.rotationZ, JPH::EAllowedDOFs::RotationZ},
    }};

    JPH::EAllowedDOFs allowed = JPH::EAllowedDOFs::None;
    for (const auto& [locked, axis] : axes) {
        if (!locked) {
            allowed = allowed | axis;
        }
    }

    return allowed;
}

Body3D::MotionLocks Simulation3D::fromJolt(JPH::EAllowedDOFs value) noexcept {
    const auto locked = [value](JPH::EAllowedDOFs axis) { return (value & axis) == JPH::EAllowedDOFs::None; };
    return {
        .x = locked(JPH::EAllowedDOFs::TranslationX),
        .y = locked(JPH::EAllowedDOFs::TranslationY),
        .z = locked(JPH::EAllowedDOFs::TranslationZ),
        .rotationX = locked(JPH::EAllowedDOFs::RotationX),
        .rotationY = locked(JPH::EAllowedDOFs::RotationY),
        .rotationZ = locked(JPH::EAllowedDOFs::RotationZ),
    };
}

JPH::Body& Simulation3D::getBody(BodyId id) const {
    return *system.GetBodyLockInterfaceNoLock().TryGetBody(Converter3D::toJoltBody(id));
}

Simulation3D::Record& Simulation3D::getRecord(BodyId id) {
    return records[getBodySlot(id)];
}

const Simulation3D::Record& Simulation3D::getRecord(BodyId id) const {
    return records[getBodySlot(id)];
}

std::size_t Simulation3D::getBodySlot(BodyId id) const noexcept {
    return Converter3D::toJoltBody(id).GetIndex();
}

bool Simulation3D::isBodyValid(BodyId id) const noexcept {
    return system.GetBodyLockInterfaceNoLock().TryGetBody(Converter3D::toJoltBody(id)) != nullptr;
}

Simulation3D::BodyOwner Simulation3D::getBodyOwner(BodyId id) const noexcept {
    const std::size_t slot = getBodySlot(id);
    return slot < records.size() ? records[slot].owner : BodyOwner::World;
}

void Simulation3D::adoptCharacterBody(const JPH::BodyID& id, std::shared_ptr<const physics3d::CollisionShape3D> shape, std::optional<float> mass) {
    const BodyId body = Converter3D::fromJoltBody(id);
    JPH::Body& joltBody = getBody(body);
    const Body3D::Options defaults{};
    BodyEvents3D::set(joltBody, defaults.events);
    Materials3D::setRule(joltBody, Body3D::Material::Friction, defaults.frictionCombine);
    Materials3D::setRule(joltBody, Body3D::Material::Restitution, defaults.restitutionCombine);

    const std::size_t slot = getBodySlot(body);
    if (slot >= records.size()) {
        records.resize(slot + 1);
    }

    Record record;
    record.shape = std::move(shape);
    record.given.mass = mass;
    record.owner = BodyOwner::Character;
    records[slot] = std::move(record);
}

void Simulation3D::setCharacterBodyShape(BodyId id, std::shared_ptr<const physics3d::CollisionShape3D> shape) {
    Record& record = getRecord(id);
    joints.followCenter(id, CollisionShape3D::of(*shape).GetCenterOfMass() - CollisionShape3D::of(*record.shape).GetCenterOfMass());
    record.shape = std::move(shape);
}

// The joints and the contacts of the body end with it, as they do for a body that the world destroys.
void Simulation3D::releaseCharacterBody(BodyId id) {
    wakeInside(getReach(id));
    joints.destroyJointsOf(id);
    recorder.removeBody(id);
    getRecord(id) = {};
}

JPH::EActivation Simulation3D::activationOf(BodyId id) const {
    return getBody(id).IsStatic() ? JPH::EActivation::DontActivate : JPH::EActivation::Activate;
}

// A dynamic body that is awake keeps the bodies it touches awake with it, and a sensor holds up nothing.
std::optional<JPH::AABox> Simulation3D::getReach(BodyId id) const {
    const JPH::Body& body = getBody(id);
    if (!body.IsInBroadPhase() || body.IsSensor() || (body.IsDynamic() && body.IsActive())) {
        return std::nullopt;
    }

    JPH::AABox reach = body.GetWorldSpaceBounds();
    reach.ExpandBy(JPH::Vec3::sReplicate(system.GetPhysicsSettings().mSpeculativeContactDistance));
    return reach;
}

JPH::AABox Simulation3D::getPartReach(BodyId id, const math::Box3D& part) const {
    JPH::AABox reach = JPH::AABox(Converter3D::toJolt(part.min), Converter3D::toJolt(part.max)).Transformed(JPH::Mat44(getBody(id).GetWorldTransform()));
    reach.ExpandBy(JPH::Vec3::sReplicate(system.GetPhysicsSettings().mSpeculativeContactDistance));
    return reach;
}

void Simulation3D::wakeInside(const std::optional<JPH::AABox>& reach) {
    if (reach) {
        system.GetBodyInterfaceNoLock().ActivateBodiesInAABox(*reach, {}, {});
    }
}

// A moving body wakes with its change and then finds what it touches, while a static body never wakes, so it wakes what it reaches now and the bodies of its joints itself.
void Simulation3D::wakeAround(BodyId id, const std::optional<JPH::AABox>& before) {
    wakeInside(before);
    if (getBody(id).IsStatic()) {
        wakeInside(getReach(id));
        joints.wakeBodiesOf(id);
    }
}

JPH::RefConst<JPH::Shape> Simulation3D::getJoltShape(const Record& record) const {
    const JPH::RefConst<JPH::Shape> base = &CollisionShape3D::of(*record.shape);
    if (!record.given.centerOfMass) {
        return base;
    }

    const JPH::Vec3 offset = Converter3D::toJolt(*record.given.centerOfMass) - base->GetCenterOfMass();
    JPH::OffsetCenterOfMassShapeSettings settings(offset, base);
    settings.SetEmbedded();
    return settings.Create().Get();
}

// A shape without a volume has no mass, and only static and kinematic bodies take one, which never use their mass, so their motion takes the mass that was set or a mass of one kilogram that Jolt needs.
JPH::MassProperties Simulation3D::getMass(const Mass& given, const JPH::Shape& shape) {
    if (!CollisionShape3D::isSolid(shape)) {
        JPH::MassProperties properties;
        properties.mMass = given.mass.value_or(1.0F);
        properties.mInertia = JPH::Mat44::sScale(given.inertia ? Converter3D::toJolt(*given.inertia) : JPH::Vec3::sReplicate(properties.mMass));
        return properties;
    }

    JPH::MassProperties properties = shape.GetMassProperties();
    if (given.mass) {
        properties.ScaleToMass(*given.mass);
    }

    if (given.inertia) {
        properties.mInertia = JPH::Mat44::sScale(Converter3D::toJolt(*given.inertia));
    }

    return properties;
}

// A change to how a body moves wakes it, so a sleeping body reacts to it at once.
void Simulation3D::wake(BodyId id) {
    const JPH::Body& body = getBody(id);
    if (!body.IsStatic() && body.IsInBroadPhase()) {
        system.GetBodyInterfaceNoLock().ActivateBody(body.GetID());
    }
}

void Simulation3D::applyMass(BodyId id) {
    JPH::Body& body = getBody(id);
    if (!body.IsDynamic()) {
        return;
    }

    JPH::MotionProperties& motion = *body.GetMotionProperties();
    motion.SetMassProperties(motion.GetAllowedDOFs(), getMass(getRecord(id).given, *body.GetShape()));
    motion.SetLinearVelocityClamped(motion.GetLinearVelocity());
    motion.SetAngularVelocityClamped(motion.GetAngularVelocity());
    wake(id);
}

// Jolt holds the points of a joint around the centers of mass of its bodies, so they follow a center that moves.
void Simulation3D::applyShape(BodyId id) {
    const JPH::Body& body = getBody(id);
    const JPH::Vec3 center = body.GetShape()->GetCenterOfMass();
    system.GetBodyInterfaceNoLock().SetShape(body.GetID(), getJoltShape(getRecord(id)), false, activationOf(id));
    joints.followCenter(id, body.GetShape()->GetCenterOfMass() - center);
    applyMass(id);
}

// The built-in backend reads no struct of a plugin, so it refuses the ones that their writers mark as required.
std::optional<Simulation3D::BodyId> Simulation3D::addBody(const Body3D::Options& options) {
    core::ContractChain::requireKnown(options.next, {}, Simulation3DClient::kName, "addBody");
    Record record;
    record.shape = options.shape;
    record.given = {.mass = options.mass, .inertia = options.inertia, .centerOfMass = options.centerOfMass};

    const JPH::RefConst<JPH::Shape> shape = getJoltShape(record);
    const bool moving = options.type != Body3D::Type::Static;
    JPH::BodyCreationSettings creation(shape, Converter3D::toJolt(options.position), Converter3D::toJolt(options.rotation), toJolt(options.type), layers.getLayer(options.filter, partOf(options.type, options.sensor)));
    creation.mAllowDynamicOrKinematic = true;
    creation.mLinearVelocity = Converter3D::toJolt(options.linearVelocity);
    creation.mAngularVelocity = Converter3D::toJolt(options.angularVelocity);
    creation.mMotionQuality = options.motionQuality == Body3D::MotionQuality::LinearCast ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete;
    creation.mAllowedDOFs = toJolt(options.locks);
    creation.mIsSensor = options.sensor;
    creation.mCollideKinematicVsNonDynamic = options.collideWithStatic;
    creation.mEnhancedInternalEdgeRemoval = options.enhancedInternalEdgeRemoval.value_or(false);
    creation.mAllowSleeping = options.sleepEnabled;
    creation.mFriction = options.friction;
    creation.mRestitution = options.restitution;
    creation.mLinearDamping = options.linearDamping;
    creation.mAngularDamping = options.angularDamping;
    creation.mMaxLinearVelocity = options.maxLinearSpeed;
    creation.mMaxAngularVelocity = options.maxAngularSpeed;
    creation.mGravityFactor = options.gravityScale;
    creation.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
    creation.mMassPropertiesOverride = getMass(record.given, *shape);

    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    JPH::Body* body = interface.CreateBody(creation);
    if (body == nullptr) {
        return std::nullopt;
    }

    BodyEvents3D::set(*body, options.events);
    Materials3D::setRule(*body, Body3D::Material::Friction, options.frictionCombine);
    Materials3D::setRule(*body, Body3D::Material::Restitution, options.restitutionCombine);
    const BodyId id = Converter3D::fromJoltBody(body->GetID());
    const std::size_t slot = getBodySlot(id);
    if (slot >= records.size()) {
        records.resize(slot + 1);
    }

    records[slot] = std::move(record);
    if (options.enabled) {
        interface.AddBody(body->GetID(), moving ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
    }

    return id;
}

// The body leaves the simulation before its joints go, so it does not wake with the bodies that they held.
void Simulation3D::destroyBody(BodyId id) {
    const std::optional<JPH::AABox> reach = getReach(id);
    recorder.removeBody(id);
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    const JPH::BodyID body = Converter3D::toJoltBody(id);
    if (interface.IsAdded(body)) {
        interface.RemoveBody(body);
    }

    joints.destroyJointsOf(id);
    interface.DestroyBody(body);
    getRecord(id) = {};
    wakeInside(reach);
}

Body3D::Type Simulation3D::getBodyType(BodyId id) const {
    switch (getBody(id).GetMotionType()) {
    case JPH::EMotionType::Static:
        return Body3D::Type::Static;
    case JPH::EMotionType::Kinematic:
        return Body3D::Type::Kinematic;
    case JPH::EMotionType::Dynamic:
        break;
    }

    return Body3D::Type::Dynamic;
}

// A body that stops moving joins the bodies that never move in the broad phase, and one that starts moving leaves them.
void Simulation3D::setBodyType(BodyId id, Body3D::Type value) {
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    const JPH::BodyID body = Converter3D::toJoltBody(id);
    const bool moving = value != Body3D::Type::Static;
    if (!moving) {
        interface.SetLinearAndAngularVelocity(body, JPH::Vec3::sZero(), JPH::Vec3::sZero());
    }

    interface.SetMotionType(body, toJolt(value), moving ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
    applyLayer(id, getBodyFilter(id));
    applyMass(id);
}

Body3D::MotionQuality Simulation3D::getMotionQuality(BodyId id) const {
    return getBody(id).GetMotionPropertiesUnchecked()->GetMotionQuality() == JPH::EMotionQuality::LinearCast ? Body3D::MotionQuality::LinearCast : Body3D::MotionQuality::Discrete;
}

void Simulation3D::setMotionQuality(BodyId id, Body3D::MotionQuality value) {
    system.GetBodyInterfaceNoLock().SetMotionQuality(Converter3D::toJoltBody(id), value == Body3D::MotionQuality::LinearCast ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete);
}

Body3D::MotionLocks Simulation3D::getMotionLocks(BodyId id) const {
    return fromJolt(getBody(id).GetMotionPropertiesUnchecked()->GetAllowedDOFs());
}

// The locks live with the mass of a body, since a locked axis takes no inertia.
void Simulation3D::setMotionLocks(BodyId id, const Body3D::MotionLocks& value) {
    JPH::Body& body = getBody(id);
    JPH::MotionProperties& motion = *body.GetMotionPropertiesUnchecked();
    motion.SetMassProperties(toJolt(value), getMass(getRecord(id).given, *body.GetShape()));
    motion.SetLinearVelocityClamped(motion.GetLinearVelocity());
    motion.SetAngularVelocityClamped(motion.GetAngularVelocity());
    wake(id);
}

Body3D::Transform Simulation3D::getBodyTransform(BodyId id) const {
    const JPH::Body& body = getBody(id);
    return {.position = Converter3D::fromJolt(body.GetPosition()), .rotation = Converter3D::fromJolt(body.GetRotation())};
}

// A body that the app places again where it stands changes nothing for the bodies around it, which stay asleep.
void Simulation3D::placeBody(BodyId id, const JPH::RVec3& position, const JPH::Quat& rotation) {
    const JPH::Body& body = getBody(id);
    const std::optional<JPH::AABox> before = getReach(id);
    const JPH::RMat44 place = body.GetCenterOfMassTransform();
    system.GetBodyInterfaceNoLock().SetPositionAndRotation(body.GetID(), position, rotation, activationOf(id));
    if (body.GetCenterOfMassTransform() != place) {
        wakeAround(id, before);
    }
}

void Simulation3D::setBodyTransform(BodyId id, const Body3D::Transform& value) {
    placeBody(id, Converter3D::toJolt(value.position), Converter3D::toJolt(value.rotation));
}

void Simulation3D::moveBody(BodyId id, const Body3D::Transform& target, float seconds) {
    system.GetBodyInterfaceNoLock().MoveKinematic(Converter3D::toJoltBody(id), Converter3D::toJolt(target.position), Converter3D::toJolt(target.rotation), seconds);
}

void Simulation3D::readBodyTransforms(std::span<const BodyId> ids, std::span<float> values) const {
    for (std::size_t index = 0; index < ids.size(); ++index) {
        const JPH::Body& body = getBody(ids[index]);
        const JPH::RVec3 position = body.GetPosition();
        const JPH::Quat rotation = body.GetRotation();
        const std::span<float> target = values.subspan(index * 7, 7);
        target[0] = position.GetX();
        target[1] = position.GetY();
        target[2] = position.GetZ();
        target[3] = rotation.GetX();
        target[4] = rotation.GetY();
        target[5] = rotation.GetZ();
        target[6] = rotation.GetW();
    }
}

void Simulation3D::writeBodyTransforms(std::span<const BodyId> ids, std::span<const float> values) {
    for (std::size_t index = 0; index < ids.size(); ++index) {
        const std::span<const float> source = values.subspan(index * 7, 7);
        placeBody(ids[index], JPH::RVec3(source[0], source[1], source[2]), JPH::Quat(source[3], source[4], source[5], source[6]).Normalized());
    }
}

math::Vec3 Simulation3D::getBodyVector(BodyId id, Body3D::Vector which) const {
    const JPH::Body& body = getBody(id);
    switch (which) {
    case Body3D::Vector::LinearVelocity:
        return Converter3D::fromJolt(body.GetLinearVelocity());
    case Body3D::Vector::AngularVelocity:
        return Converter3D::fromJolt(body.GetAngularVelocity());
    case Body3D::Vector::CenterOfMass:
        return Converter3D::fromJolt(body.GetShape()->GetCenterOfMass());
    case Body3D::Vector::Inertia: {
        const JPH::Mat44 inertia = getMass(getRecord(id).given, *body.GetShape()).mInertia;
        return {inertia(0, 0), inertia(1, 1), inertia(2, 2)};
    }
    case Body3D::Vector::WorldCenter:
        break;
    }

    return Converter3D::fromJolt(body.GetCenterOfMassPosition());
}

void Simulation3D::setBodyVector(BodyId id, Body3D::Vector which, math::Vec3 value) {
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    switch (which) {
    case Body3D::Vector::LinearVelocity:
        interface.SetLinearVelocity(Converter3D::toJoltBody(id), Converter3D::toJolt(value));
        return;
    case Body3D::Vector::AngularVelocity:
        interface.SetAngularVelocity(Converter3D::toJoltBody(id), Converter3D::toJolt(value));
        return;
    case Body3D::Vector::CenterOfMass:
        getRecord(id).given.centerOfMass = value;
        applyShape(id);
        return;
    case Body3D::Vector::Inertia:
        getRecord(id).given.inertia = value;
        applyMass(id);
        return;
    case Body3D::Vector::WorldCenter:
        break;
    }
}

float Simulation3D::getBodyValue(BodyId id, Body3D::Value which) const {
    const JPH::Body& body = getBody(id);
    const JPH::MotionProperties& motion = *body.GetMotionPropertiesUnchecked();
    switch (which) {
    case Body3D::Value::Mass:
        return CollisionShape3D::isSolid(*body.GetShape()) || getRecord(id).given.mass ? getMass(getRecord(id).given, *body.GetShape()).mMass : 0.0F;
    case Body3D::Value::LinearDamping:
        return motion.GetLinearDamping();
    case Body3D::Value::AngularDamping:
        return motion.GetAngularDamping();
    case Body3D::Value::GravityScale:
        return motion.GetGravityFactor();
    case Body3D::Value::MaxLinearSpeed:
        return motion.GetMaxLinearVelocity();
    case Body3D::Value::MaxAngularSpeed:
        return motion.GetMaxAngularVelocity();
    case Body3D::Value::Friction:
        return body.GetFriction();
    case Body3D::Value::Restitution:
        break;
    }

    return body.GetRestitution();
}

void Simulation3D::setBodyValue(BodyId id, Body3D::Value which, float value) {
    JPH::Body& body = getBody(id);
    JPH::MotionProperties& motion = *body.GetMotionPropertiesUnchecked();
    switch (which) {
    case Body3D::Value::Mass:
        getRecord(id).given.mass = value;
        applyMass(id);
        return;
    case Body3D::Value::LinearDamping:
        motion.SetLinearDamping(value);
        return;
    case Body3D::Value::AngularDamping:
        motion.SetAngularDamping(value);
        return;
    case Body3D::Value::GravityScale:
        motion.SetGravityFactor(value);
        wake(id);
        return;
    case Body3D::Value::MaxLinearSpeed:
        motion.SetMaxLinearVelocity(value);
        return;
    case Body3D::Value::MaxAngularSpeed:
        motion.SetMaxAngularVelocity(value);
        return;
    case Body3D::Value::Friction:
        body.SetFriction(value);
        wake(id);
        wakeAround(id, getReach(id));
        return;
    case Body3D::Value::Restitution:
        body.SetRestitution(value);
        return;
    }
}

bool Simulation3D::hasBodyFlag(BodyId id, Body3D::Flag which) const {
    const JPH::Body& body = getBody(id);
    switch (which) {
    case Body3D::Flag::SleepEnabled:
        return body.GetAllowSleeping();
    case Body3D::Flag::Awake:
        return body.IsActive();
    case Body3D::Flag::Sensor:
        return body.IsSensor();
    case Body3D::Flag::CollideWithStatic:
        return body.GetCollideKinematicVsNonDynamic();
    case Body3D::Flag::EnhancedInternalEdgeRemoval:
        return body.GetEnhancedInternalEdgeRemoval();
    case Body3D::Flag::Enabled:
        break;
    }

    return body.IsInBroadPhase();
}

// Waking or sending to sleep acts only on a moving body in the simulation, since a static body never sleeps nor wakes and a body that is not enabled takes no part.
void Simulation3D::setBodyFlag(BodyId id, Body3D::Flag which, bool value) {
    JPH::Body& body = getBody(id);
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    switch (which) {
    case Body3D::Flag::SleepEnabled:
        body.SetAllowSleeping(value);
        return;
    case Body3D::Flag::Awake:
        if (body.IsStatic() || !body.IsInBroadPhase()) {
            return;
        }

        if (value) {
            interface.ActivateBody(body.GetID());
        } else {
            interface.DeactivateBody(body.GetID());
        }

        return;
    case Body3D::Flag::Sensor: {
        const std::optional<JPH::AABox> before = getReach(id);
        body.SetIsSensor(value);
        applyLayer(id, getBodyFilter(id));
        wake(id);
        wakeAround(id, before);
        return;
    }
    case Body3D::Flag::CollideWithStatic:
        body.SetCollideKinematicVsNonDynamic(value);
        return;
    case Body3D::Flag::EnhancedInternalEdgeRemoval:
        body.SetEnhancedInternalEdgeRemoval(value);
        return;
    case Body3D::Flag::Enabled: {
        if (value == body.IsInBroadPhase()) {
            return;
        }

        const std::optional<JPH::AABox> before = getReach(id);
        if (value) {
            interface.AddBody(body.GetID(), activationOf(id));
        } else {
            recorder.removeBody(id);
            interface.RemoveBody(body.GetID());
            joints.wakeBodiesOf(id);
        }

        wakeAround(id, before);
        return;
    }
    }
}

Body3D::CombineRule Simulation3D::getCombineRule(BodyId id, Body3D::Material which) const {
    return Materials3D::getRule(getBody(id), which);
}

void Simulation3D::setCombineRule(BodyId id, Body3D::Material which, Body3D::CombineRule value) {
    Materials3D::setRule(getBody(id), which, value);
}

void Simulation3D::resetMass(BodyId id) {
    getRecord(id).given = {};
    applyShape(id);
}

math::Vec3 Simulation3D::getVelocityAt(BodyId id, math::Vec3 point) const {
    return Converter3D::fromJolt(getBody(id).GetPointVelocity(Converter3D::toJolt(point)));
}

math::Mat3 Simulation3D::getBodyInverseInertia(BodyId id) const {
    const JPH::Mat44 inverse = getBody(id).GetInverseInertia();
    return math::Mat3::fromColumns(Converter3D::fromJolt(inverse.GetColumn3(0)), Converter3D::fromJolt(inverse.GetColumn3(1)), Converter3D::fromJolt(inverse.GetColumn3(2)));
}

// A force and a torque act in the next step, so a body that is not enabled takes none, while an impulse changes the velocity that it keeps.
void Simulation3D::pushBody(BodyId id, Body3D::Push which, math::Vec3 value, std::optional<math::Vec3> point, bool wake) {
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    const JPH::BodyID body = Converter3D::toJoltBody(id);
    const JPH::Vec3 amount = Converter3D::toJolt(value);
    const JPH::EActivation activation = wake && interface.IsAdded(body) ? JPH::EActivation::Activate : JPH::EActivation::DontActivate;
    switch (which) {
    case Body3D::Push::Force:
        if (point) {
            interface.AddForce(body, amount, Converter3D::toJolt(*point), activation);
        } else {
            interface.AddForce(body, amount, activation);
        }

        return;
    case Body3D::Push::Impulse:
        if (point) {
            interface.AddImpulse(body, amount, Converter3D::toJolt(*point));
        } else {
            interface.AddImpulse(body, amount);
        }

        return;
    case Body3D::Push::Torque:
        interface.AddTorque(body, amount, activation);
        return;
    case Body3D::Push::AngularImpulse:
        interface.AddAngularImpulse(body, amount);
        return;
    }
}

// The body interface of Jolt wakes a body that floats and starts its sleep timer again, so water that does not wake floats an awake body through the body itself.
bool Simulation3D::applyBuoyancy(BodyId id, const Body3D::Water& water, math::Vec3 gravity, float deltaSeconds, bool wake) {
    const JPH::RVec3 surface = Converter3D::toJolt(water.surface);
    const JPH::Vec3 normal = Converter3D::toJolt(water.normal);
    const JPH::Vec3 flow = Converter3D::toJolt(water.flow);
    const JPH::Vec3 pull = Converter3D::toJolt(gravity);
    JPH::Body& body = getBody(id);
    if (!body.IsInBroadPhase()) {
        return false;
    }

    if (wake) {
        return system.GetBodyInterfaceNoLock().ApplyBuoyancyImpulse(Converter3D::toJoltBody(id), surface, normal, water.buoyancy, water.linearDrag, water.angularDrag, flow, pull, deltaSeconds);
    }

    return body.IsActive() && body.ApplyBuoyancyImpulse(surface, normal, water.buoyancy, water.linearDrag, water.angularDrag, flow, pull, deltaSeconds);
}

Simulation3D::Forces Simulation3D::takeBodyForces(BodyId id) {
    JPH::Body& body = getBody(id);
    const Forces forces{.force = Converter3D::fromJolt(body.GetAccumulatedForce()), .torque = Converter3D::fromJolt(body.GetAccumulatedTorque())};
    body.ResetForce();
    body.ResetTorque();
    return forces;
}

void Simulation3D::addIgnoredPair(BodyId first, BodyId second) {
    contacts.addPair(first, second);
}

void Simulation3D::removeIgnoredPair(BodyId first, BodyId second) {
    contacts.removePair(first, second);
}

void Simulation3D::readJointRows(BodyId body, std::vector<JointRow>& rows) const {
    joints.readRows(body, rows);
}

void Simulation3D::markJointSolved(JointId id, const Forces& load) {
    joints.markSolved(id, load);
}

math::Box3D Simulation3D::getBodyBounds(BodyId id) const {
    return Converter3D::fromJolt(getBody(id).GetWorldSpaceBounds());
}

Layers3D::Part Simulation3D::partOf(Body3D::Type type, bool sensor) noexcept {
    if (sensor) {
        return Layers3D::Part::Sensor;
    }

    return type == Body3D::Type::Static ? Layers3D::Part::Static : Layers3D::Part::Moving;
}

void Simulation3D::applyLayer(BodyId id, const CollisionFilter3D& filter) {
    const JPH::Body& body = getBody(id);
    const JPH::ObjectLayer layer = layers.getLayer(filter, partOf(getBodyType(id), body.IsSensor()));
    system.GetBodyInterfaceNoLock().SetObjectLayer(body.GetID(), layer);
}

Body3D::Events Simulation3D::getBodyEvents(BodyId id) const {
    return BodyEvents3D::get(getBody(id).GetUserData());
}

void Simulation3D::setBodyEvents(BodyId id, const Body3D::Events& value) {
    BodyEvents3D::set(getBody(id), value);
}

CollisionFilter3D Simulation3D::getBodyFilter(BodyId id) const {
    return layers.getFilter(getBody(id).GetObjectLayer());
}

void Simulation3D::setBodyFilter(BodyId id, const CollisionFilter3D& value) {
    const std::optional<JPH::AABox> before = getReach(id);
    applyLayer(id, value);
    wake(id);
    wakeAround(id, before);
}

std::shared_ptr<const physics3d::CollisionShape3D> Simulation3D::getBodyShape(BodyId id) const {
    return getRecord(id).shape;
}

void Simulation3D::setBodyShape(BodyId id, const std::shared_ptr<const physics3d::CollisionShape3D>& value, const std::optional<math::Box3D>& changed) {
    const std::optional<JPH::AABox> before = getReach(id);
    getRecord(id).shape = value;
    applyShape(id);
    if (!changed) {
        wakeAround(id, before);
    } else if (before) {
        wakeInside(getPartReach(id, *changed));
    }
}

std::size_t Simulation3D::getChildCount(BodyId id) const {
    return getCompound(id).GetNumSubShapes();
}

std::vector<physics3d::CollisionShape3D::Child> Simulation3D::copyChildren(BodyId id) const {
    return std::get<physics3d::CollisionShape3D::MutableCompound>(getRecord(id).shape->getGeometry()).children;
}

const JPH::MutableCompoundShape& Simulation3D::getCompound(BodyId id) const {
    return dynamic_cast<const JPH::MutableCompoundShape&>(CollisionShape3D::of(*getRecord(id).shape));
}

// Jolt keeps the children of a compound around its center of mass, which moves as children change, so the body keeps where its shape is in the world.
void Simulation3D::placeCompound(BodyId id, JPH::MutableCompoundShape& compound, std::vector<physics3d::CollisionShape3D::Child> children) {
    const std::optional<JPH::AABox> before = getReach(id);
    compound.AdjustCenterOfMass();
    const physics3d::CollisionShape3D::MutableCompound held{.children = std::move(children)};
    getRecord(id).shape = std::make_shared<const CollisionShape3D>(physics3d::CollisionShape3D::Kind::MutableCompound, JPH::RefConst<JPH::Shape>(&compound), CollisionShape3D::isSolid(compound), held);
    applyShape(id);
    wakeAround(id, before);
}

std::size_t Simulation3D::addChild(BodyId id, const physics3d::CollisionShape3D::Child& child) {
    const JPH::Ref<JPH::MutableCompoundShape> compound = getCompound(id).Clone();
    const JPH::uint index = compound->AddShape(Converter3D::toJolt(child.position), Converter3D::toJolt(child.rotation), &CollisionShape3D::of(*child.shape));
    std::vector<physics3d::CollisionShape3D::Child> children = copyChildren(id);
    children.push_back(child);
    placeCompound(id, *compound, std::move(children));
    return index;
}

void Simulation3D::removeChild(BodyId id, std::size_t index) {
    const JPH::Ref<JPH::MutableCompoundShape> compound = getCompound(id).Clone();
    compound->RemoveShape(static_cast<JPH::uint>(index));
    std::vector<physics3d::CollisionShape3D::Child> children = copyChildren(id);
    children.erase(children.begin() + static_cast<std::ptrdiff_t>(index));
    placeCompound(id, *compound, std::move(children));
}

void Simulation3D::setChildTransform(BodyId id, std::size_t index, const Body3D::Transform& value) {
    const JPH::Ref<JPH::MutableCompoundShape> compound = getCompound(id).Clone();
    compound->ModifyShape(static_cast<JPH::uint>(index), Converter3D::toJolt(value.position), Converter3D::toJolt(value.rotation));
    std::vector<physics3d::CollisionShape3D::Child> children = copyChildren(id);
    children[index].position = value.position;
    children[index].rotation = value.rotation;
    placeCompound(id, *compound, std::move(children));
}

std::optional<Simulation3D::SoftBodyId> Simulation3D::addSoftBody(const SoftBody3D::Options& options) {
    return softBodies.add(options);
}

void Simulation3D::destroySoftBody(SoftBodyId id) {
    const std::optional<JPH::AABox> reach = getReach(id);
    softBodies.destroy(id);
    wakeInside(reach);
}

bool Simulation3D::isSoftBodyValid(SoftBodyId id) const noexcept {
    return softBodies.isValid(id);
}

std::shared_ptr<const physics3d::SoftBodyShape3D> Simulation3D::getSoftBodyShape(SoftBodyId id) const {
    return softBodies.getShape(id);
}

math::Box3D Simulation3D::getSoftBodyBounds(SoftBodyId id) const {
    return softBodies.getBounds(id);
}

bool Simulation3D::isSoftBodyAwake(SoftBodyId id) const {
    return softBodies.isAwake(id);
}

void Simulation3D::setSoftBodyAwake(SoftBodyId id, bool value) {
    softBodies.setAwake(id, value);
}

int Simulation3D::getSoftBodyIterations(SoftBodyId id) const {
    return softBodies.getIterations(id);
}

void Simulation3D::setSoftBodyIterations(SoftBodyId id, int value) {
    softBodies.setIterations(id, value);
}

float Simulation3D::getSoftBodyValue(SoftBodyId id, SoftBody3D::Value which) const {
    return softBodies.getValue(id, which);
}

void Simulation3D::setSoftBodyValue(SoftBodyId id, SoftBody3D::Value which, float value) {
    softBodies.setValue(id, which, value);
}

CollisionFilter3D Simulation3D::getSoftBodyFilter(SoftBodyId id) const {
    return softBodies.getFilter(id);
}

void Simulation3D::setSoftBodyFilter(SoftBodyId id, const CollisionFilter3D& value) {
    const std::optional<JPH::AABox> before = getReach(id);
    softBodies.setFilter(id, value);
    wakeInside(before);
}

void Simulation3D::readSoftBodyVertices(SoftBodyId id, SoftBody3D::VertexData which, std::span<float> values) const {
    softBodies.readVertices(id, which, values);
}

void Simulation3D::writeSoftBodyVelocities(SoftBodyId id, std::span<const float> values) {
    softBodies.writeVelocities(id, values);
}

bool Simulation3D::isSoftBodyVertexPinned(SoftBodyId id, std::uint32_t vertex) const {
    return softBodies.isPinned(id, vertex);
}

void Simulation3D::setSoftBodyVertexPinned(SoftBodyId id, std::uint32_t vertex, bool value) {
    softBodies.setPinned(id, vertex, value);
}

void Simulation3D::moveSoftBodyVertex(SoftBodyId id, std::uint32_t vertex, math::Vec3 target, float seconds) {
    softBodies.moveVertex(id, vertex, target, seconds);
}

void Simulation3D::blowSoftBody(SoftBodyId id, math::Vec3 air, float drag, bool acceleration, float deltaSeconds) {
    softBodies.blow(id, air, drag, acceleration, deltaSeconds);
}

void Simulation3D::skinSoftBody(SoftBodyId id, std::span<const math::Mat4> matrices, bool hard) {
    softBodies.skin(id, matrices, hard);
}

void Simulation3D::collectSoftBodies(const math::Box3D& box, std::uint32_t mask, std::vector<SoftBodyId>& ids) const {
    softBodies.collect(box, mask, ids);
}

void Simulation3D::collectActiveBodies(std::vector<BodyId>& ids) const {
    ids.clear();
    const JPH::uint count = system.GetNumActiveBodies(JPH::EBodyType::RigidBody);
    const JPH::BodyID* active = system.GetActiveBodiesUnsafe(JPH::EBodyType::RigidBody);
    for (JPH::uint index = 0; index < count; ++index) {
        ids.push_back(Converter3D::fromJoltBody(active[index]));
    }
}

void Simulation3D::collectBodies(std::vector<BodyId>& ids) const {
    ids.clear();
    system.GetBodies(layoutBodies);
    const JPH::BodyLockInterfaceNoLock& locks = system.GetBodyLockInterfaceNoLock();
    for (const JPH::BodyID& id : layoutBodies) {
        const JPH::Body* body = locks.TryGetBody(id);
        if (body != nullptr && !body->IsSoftBody()) {
            ids.push_back(Converter3D::fromJoltBody(id));
        }
    }
}

void Simulation3D::collectJoints(std::vector<JointId>& ids) const {
    joints.collect(ids);
}

std::unique_ptr<CharacterMotion3D> Simulation3D::createCharacter(const Character3D::Options& options) {
    return std::make_unique<VirtualCharacter3D>(*this, allocator, characters, options);
}

std::unique_ptr<RigidCharacterMotion3D> Simulation3D::createRigidCharacter(const RigidCharacter3D::Options& options) {
    return std::make_unique<DynamicCharacter3D>(*this, options);
}

std::unique_ptr<WheeledVehicleMotion3D> Simulation3D::createWheeledVehicle(BodyId chassis, const WheeledVehicle3D::Options& options) {
    auto motion = std::make_unique<WheeledConstraint3D>(system, getBody(chassis), options);
    setBodyOwner(chassis, BodyOwner::Vehicle);
    return motion;
}

std::unique_ptr<TrackedVehicleMotion3D> Simulation3D::createTrackedVehicle(BodyId chassis, const TrackedVehicle3D::Options& options) {
    auto motion = std::make_unique<TrackedConstraint3D>(system, getBody(chassis), options);
    setBodyOwner(chassis, BodyOwner::Vehicle);
    return motion;
}

void Simulation3D::setBodyOwner(BodyId id, BodyOwner owner) {
    getRecord(id).owner = owner;
}

math::Box3D Simulation3D::getBounds() const {
    const JPH::AABox bounds = system.GetBroadPhaseQuery().GetBounds();
    if (!bounds.IsValid()) {
        return {.min = {1.0F, 1.0F, 1.0F}, .max = {}};
    }

    return Converter3D::fromJolt(bounds);
}

std::optional<Simulation3D::Hit> Simulation3D::castRay(const math::Ray3D& ray, Collect collect, const QueryFilter& filter) const {
    return queries.castRay(ray, collect, filter);
}

void Simulation3D::castRayAll(const math::Ray3D& ray, const QueryFilter& filter, std::vector<Hit>& hits) const {
    queries.castRayAll(ray, filter, hits);
}

std::optional<Simulation3D::Hit> Simulation3D::castShape(const physics3d::CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, Collect collect, const QueryFilter& filter) const {
    return queries.castShape(CollisionShape3D::of(shape), start, motion, collect, filter);
}

void Simulation3D::castShapeAll(const physics3d::CollisionShape3D& shape, const Body3D::Transform& start, math::Vec3 motion, const QueryFilter& filter, std::vector<Hit>& hits) const {
    queries.castShapeAll(CollisionShape3D::of(shape), start, motion, filter, hits);
}

void Simulation3D::collideShape(const physics3d::CollisionShape3D& shape, const Body3D::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const {
    queries.collideShape(CollisionShape3D::of(shape), transform, filter, hits);
}

void Simulation3D::collideContacts(const physics3d::CollisionShape3D& shape, const Body3D::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const {
    queries.collideContacts(CollisionShape3D::of(shape), transform, filter, hits);
}

void Simulation3D::queryPoint(math::Vec3 point, const QueryFilter& filter, std::vector<BodyId>& bodies) const {
    queries.queryPoint(point, filter, bodies);
}

void Simulation3D::querySphere(const math::Sphere3D& sphere, const QueryFilter& filter, std::vector<BodyId>& bodies) const {
    queries.querySphere(sphere, filter, bodies);
}

void Simulation3D::queryBox(const math::Box3D& box, const QueryFilter& filter, std::vector<BodyId>& bodies) const {
    queries.queryBox(box, filter, bodies);
}

Simulation3D::JointId Simulation3D::addJoint(Joint3D::Type type, BodyId first, std::optional<BodyId> second, const Joint3D::Options& options) {
    return joints.create(type, first, second, options);
}

void Simulation3D::destroyJoint(JointId id) {
    joints.destroy(id);
}

bool Simulation3D::isJointValid(JointId id) const noexcept {
    return joints.isValid(id);
}

Joint3D::Type Simulation3D::getJointType(JointId id) const {
    return joints.getType(id);
}

std::pair<Simulation3D::BodyId, std::optional<Simulation3D::BodyId>> Simulation3D::getJointBodies(JointId id) const {
    return joints.getBodies(id);
}

bool Simulation3D::isJointEnabled(JointId id) const {
    return joints.isEnabled(id);
}

void Simulation3D::setJointEnabled(JointId id, bool value) {
    joints.setEnabled(id, value);
}

int Simulation3D::getJointPriority(JointId id) const {
    return joints.getPriority(id);
}

void Simulation3D::setJointPriority(JointId id, int value) {
    joints.setPriority(id, value);
}

Joint3D::Load Simulation3D::getJointLoad(JointId id) const {
    return joints.getLoad(id, subStep);
}

float Simulation3D::getJointValue(JointId id, Joint3D::Value which) const {
    return joints.getValue(id, which);
}

void Simulation3D::setJointValue(JointId id, Joint3D::Value which, float value) {
    joints.setValue(id, which, value);
}

void Simulation3D::setJointLimits(JointId id, float lower, float upper) {
    joints.setLimits(id, lower, upper);
}

Joint3D::Spring Simulation3D::getLimitSpring(JointId id) const {
    return joints.getLimitSpring(id);
}

void Simulation3D::setLimitSpring(JointId id, const Joint3D::Spring& value) {
    joints.setLimitSpring(id, value);
}

Joint3D::Motor Simulation3D::getJointMotor(JointId id, Joint3D::MotorSlot slot) const {
    return joints.getMotor(id, slot);
}

void Simulation3D::setJointMotor(JointId id, Joint3D::MotorSlot slot, const Joint3D::Motor& value) {
    joints.setMotor(id, slot, value);
}

math::Quat Simulation3D::getTargetRotation(JointId id) const {
    return joints.getTargetRotation(id);
}

void Simulation3D::setTargetRotation(JointId id, const math::Quat& value) {
    joints.setTargetRotation(id, value);
}

math::Vec3 Simulation3D::getTargetAngularVelocity(JointId id) const {
    return joints.getTargetAngularVelocity(id);
}

void Simulation3D::setTargetAngularVelocity(JointId id, math::Vec3 value) {
    joints.setTargetAngularVelocity(id, value);
}

Joint3D::AxisSettings Simulation3D::getJointAxis(JointId id, Joint3D::Axis axis) const {
    return joints.getAxis(id, axis);
}

void Simulation3D::setJointAxis(JointId id, Joint3D::Axis axis, const Joint3D::AxisSettings& value) {
    joints.setAxis(id, axis, value);
}

} // namespace haylen::physics3d::jolt
