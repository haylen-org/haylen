#include "3d/physics/jolt/Simulation.hpp"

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
#include "3d/physics/jolt/CollisionShape3D.hpp"
#include "3d/physics/jolt/Converter.hpp"
#include "3d/physics/jolt/DebugRenderer3D.hpp"
#include "3d/physics/jolt/DynamicCharacter3D.hpp"
#include "3d/physics/jolt/Materials.hpp"
#include "3d/physics/jolt/StateHasher.hpp"
#include "3d/physics/jolt/StateReader3D.hpp"
#include "3d/physics/jolt/StateWriter3D.hpp"
#include "3d/physics/jolt/TrackedConstraint3D.hpp"
#include "3d/physics/jolt/VirtualCharacter3D.hpp"
#include "3d/physics/jolt/WheeledConstraint3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/core/ContractChain.hpp"

namespace haylen::physics3d::jolt {

// Jolt picks the number of mutexes of the bodies itself when it receives none.
Simulation::Simulation(const WorldSettings& settings, core::JobSystem* jobSystem) : allocator(getStepMemory(settings)), jobs(std::make_shared<StepJobs>(jobSystem, settings.threads)), velocities(static_cast<JPH::uint>(settings.maxBodies)), recorder(contacts, velocities, static_cast<JPH::uint>(settings.maxBodies)) {
    const auto maxBodies = static_cast<JPH::uint>(settings.maxBodies);
    const auto maxBodyPairs = static_cast<JPH::uint>(settings.maxBodyPairs);
    const auto maxContactConstraints = static_cast<JPH::uint>(settings.maxContactConstraints);
    system.Init(maxBodies, 0, maxBodyPairs, maxContactConstraints, layers.getBroadPhaseLayers(), layers.getBroadPhaseFilter(), layers.getPairFilter());
    Materials::install(system);
    system.SetContactListener(&recorder);
    system.SetBodyActivationListener(&recorder);
    system.AddStepListener(&velocities);
    configure(settings);
}

Simulation::~Simulation() = default;

std::size_t Simulation::getStepMemory(const WorldSettings& settings) {
    const auto contacts = static_cast<std::size_t>(settings.maxContactConstraints);
    const auto bodies = static_cast<std::size_t>(settings.maxBodies);
    const auto pairs = static_cast<std::size_t>(JPH::PhysicsSettings().mMaxInFlightBodyPairs);
    const std::size_t contactBytes = contacts * (JPH::ContactConstraintManager::cMaxConstraintSize + kContactBytes);
    return contactBytes + pairs * sizeof(JPH::BodyPair) + bodies * kBodyBytes + kMegabyte;
}

void Simulation::configure(const WorldSettings& settings) {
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
    system.SetGravity(Converter::toJolt(settings.gravity));
    recorder.setHitThreshold(settings.hitThreshold);
    collisionSteps = settings.collisionSteps;
}

Simulation::StepReport Simulation::step(float deltaSeconds) {
    const bool parallel = system.GetNumActiveBodies(JPH::EBodyType::RigidBody) >= kParallelBodies || softBodies.countActiveVertices() >= kParallelSoftVertices;
    jobs->setParallel(parallel);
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

std::span<const Simulation::Event> Simulation::getEvents() const noexcept {
    return recorder.getEvents();
}

void Simulation::setContactHandler(ContactHandler* handler) {
    recorder.setHandler(handler);
}

WorldStats Simulation::getStats() const {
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

std::uint64_t Simulation::computeStateHash() const {
    StateHasher hasher;
    system.SaveState(hasher);
    return hasher.getHash();
}

void Simulation::saveState(std::vector<std::byte>& bytes) const {
    StateWriter3D writer(bytes);
    system.GetBodies(layoutBodies);
    for (const JPH::BodyID& id : layoutBodies) {
        const JPH::Body& body = getBody(Converter::fromJoltBody(id));
        writer.Write(body.IsInBroadPhase());
        if (!body.IsInBroadPhase()) {
            body.SaveState(writer);
        }
    }

    system.SaveState(writer);
    recorder.saveState(writer);
    for (const VirtualCharacter3D* character : virtualCharacters) {
        character->saveState(writer);
    }

    joints.saveMotors(writer);
}

// The bytes are those that a world of the same layout saved, so a part that Jolt, the recorder or a character cannot read, or bytes left after the last part, mean a defect of the engine.
bool Simulation::restoreState(std::span<const std::byte> bytes) {
    StateReader3D reader(bytes);
    system.GetBodies(layoutBodies);
    for (const JPH::BodyID& id : layoutBodies) {
        restoreEnabled(id, reader);
    }

    if (!system.RestoreState(reader)) {
        return false;
    }

    recorder.restoreState(reader);
    for (VirtualCharacter3D* character : virtualCharacters) {
        character->restoreState(reader);
    }

    joints.restoreMotors(reader);
    return !reader.IsFailed() && reader.IsEOF();
}

// Jolt saves only the bodies in the simulation and wakes a body that the state holds awake wherever it is, so every body enters or leaves the simulation as the state had it first. One outside it is never awake and stands in no broad phase that a restore through the system would tell, so it reads its own state.
void Simulation::restoreEnabled(const JPH::BodyID& id, StateReader3D& reader) {
    JPH::Body& body = getBody(Converter::fromJoltBody(id));
    bool enabled = false;
    reader.Read(enabled);
    if (enabled && !body.IsInBroadPhase()) {
        system.GetBodyInterfaceNoLock().AddBody(id, JPH::EActivation::DontActivate);
    }

    if (!enabled && body.IsInBroadPhase()) {
        system.GetBodyInterfaceNoLock().RemoveBody(id);
    }

    if (!enabled) {
        body.RestoreState(reader);
    }
}

std::uint64_t Simulation::computeLayoutHash() const {
    StateHasher hasher;
    system.GetBodies(layoutBodies);
    const JPH::BodyInterface& bodies = system.GetBodyInterfaceNoLock();
    for (const JPH::BodyID& id : layoutBodies) {
        hasher.Write(id.GetIndexAndSequenceNumber());
        hasher.Write(bodies.GetMotionType(id));
    }

    hasher.Write(static_cast<JPH::uint64>(system.GetConstraints().size()));
    hasher.Write(static_cast<JPH::uint64>(virtualCharacters.size()));
    return hasher.getHash();
}

// Jolt draws every shape as the edges of its triangles, so a virtual character draws through its inner body, which Jolt moves with it.
void Simulation::drawDebug(const debug::DebugDrawClient& target) {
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
void Simulation::shiftOrigin(math::Vec3 offset) {
    const JPH::Vec3 shift = Converter::toJolt(offset);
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
        const Body::Transform place = character->getTransform();
        character->setTransform({.position = place.position - offset, .rotation = place.rotation});
    }

    system.OptimizeBroadPhase();
}

void Simulation::joinCharacter(VirtualCharacter3D& character) {
    virtualCharacters.push_back(&character);
}

void Simulation::leaveCharacter(VirtualCharacter3D& character) {
    std::erase(virtualCharacters, &character);
}

JPH::EMotionType Simulation::toJolt(Body::Type value) noexcept {
    switch (value) {
    case Body::Type::Static:
        return JPH::EMotionType::Static;
    case Body::Type::Kinematic:
        return JPH::EMotionType::Kinematic;
    case Body::Type::Dynamic:
        break;
    }

    return JPH::EMotionType::Dynamic;
}

JPH::EAllowedDOFs Simulation::toJolt(const Body::MotionLocks& value) noexcept {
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

Body::MotionLocks Simulation::fromJolt(JPH::EAllowedDOFs value) noexcept {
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

JPH::Body& Simulation::getBody(BodyId id) const {
    return *system.GetBodyLockInterfaceNoLock().TryGetBody(Converter::toJoltBody(id));
}

Simulation::Record& Simulation::getRecord(BodyId id) {
    return records[getBodySlot(id)];
}

const Simulation::Record& Simulation::getRecord(BodyId id) const {
    return records[getBodySlot(id)];
}

std::size_t Simulation::getBodySlot(BodyId id) const noexcept {
    return Converter::toJoltBody(id).GetIndex();
}

bool Simulation::isBodyValid(BodyId id) const noexcept {
    return system.GetBodyLockInterfaceNoLock().TryGetBody(Converter::toJoltBody(id)) != nullptr;
}

Simulation::BodyOwner Simulation::getBodyOwner(BodyId id) const noexcept {
    const std::size_t slot = getBodySlot(id);
    return slot < records.size() ? records[slot].owner : BodyOwner::World;
}

void Simulation::adoptCharacterBody(const JPH::BodyID& id, std::shared_ptr<const physics3d::CollisionShape3D> shape, std::optional<float> mass) {
    const BodyId body = Converter::fromJoltBody(id);
    JPH::Body& joltBody = getBody(body);
    const Body::Options defaults{};
    BodyEvents3D::set(joltBody, defaults.events);
    Materials::setRule(joltBody, Body::Material::Friction, defaults.frictionCombine);
    Materials::setRule(joltBody, Body::Material::Restitution, defaults.restitutionCombine);

    const std::size_t slot = getBodySlot(body);
    if (slot >= records.size()) {
        records.resize(slot + 1);
    }

    Record record;
    record.shape = std::move(shape);
    record.mass = mass;
    record.owner = BodyOwner::Character;
    records[slot] = std::move(record);
}

void Simulation::setCharacterBodyShape(BodyId id, std::shared_ptr<const physics3d::CollisionShape3D> shape) {
    getRecord(id).shape = std::move(shape);
}

// The joints and the contacts of the body end with it, as they do for a body that the world destroys.
void Simulation::releaseCharacterBody(BodyId id) {
    wakeInside(getReach(id));
    joints.destroyJointsOf(id);
    recorder.removeBody(id);
    getRecord(id) = {};
}

JPH::EActivation Simulation::activationOf(BodyId id) const {
    return getBody(id).IsStatic() ? JPH::EActivation::DontActivate : JPH::EActivation::Activate;
}

// A dynamic body that is awake keeps the bodies it touches awake with it, and a sensor holds up nothing.
std::optional<JPH::AABox> Simulation::getReach(BodyId id) const {
    const JPH::Body& body = getBody(id);
    if (!body.IsInBroadPhase() || body.IsSensor() || (body.IsDynamic() && body.IsActive())) {
        return std::nullopt;
    }

    JPH::AABox reach = body.GetWorldSpaceBounds();
    reach.ExpandBy(JPH::Vec3::sReplicate(system.GetPhysicsSettings().mSpeculativeContactDistance));
    return reach;
}

JPH::AABox Simulation::getPartReach(BodyId id, const math::Box3D& part) const {
    JPH::AABox reach = JPH::AABox(Converter::toJolt(part.min), Converter::toJolt(part.max)).Transformed(JPH::Mat44(getBody(id).GetWorldTransform()));
    reach.ExpandBy(JPH::Vec3::sReplicate(system.GetPhysicsSettings().mSpeculativeContactDistance));
    return reach;
}

void Simulation::wakeInside(const std::optional<JPH::AABox>& reach) {
    if (reach) {
        system.GetBodyInterfaceNoLock().ActivateBodiesInAABox(*reach, {}, {});
    }
}

// A moving body wakes with its change and then finds what it touches, while a static body never wakes, so it wakes what it reaches now and the bodies of its joints itself.
void Simulation::wakeAround(BodyId id, const std::optional<JPH::AABox>& before) {
    wakeInside(before);
    if (getBody(id).IsStatic()) {
        wakeInside(getReach(id));
        joints.wakeBodiesOf(id);
    }
}

void Simulation::takeShape(Record& record, const std::shared_ptr<const physics3d::CollisionShape3D>& shape) const {
    record.compound = nullptr;
    record.children.clear();
    if (shape->getKind() != physics3d::CollisionShape3D::Kind::MutableCompound) {
        record.shape = shape;
        return;
    }

    const auto& source = dynamic_cast<const JPH::MutableCompoundShape&>(CollisionShape3D::of(*shape));
    record.compound = source.Clone();
    record.children = std::get<physics3d::CollisionShape3D::MutableCompound>(shape->getGeometry()).children;
    record.shape = makeCompoundShape(record);
}

// The shape of the engine that reports the own compound of a body, with the children it holds now.
std::shared_ptr<const physics3d::CollisionShape3D> Simulation::makeCompoundShape(const Record& record) {
    const physics3d::CollisionShape3D::MutableCompound held{.children = record.children};
    return std::make_shared<const CollisionShape3D>(physics3d::CollisionShape3D::Kind::MutableCompound, JPH::RefConst<JPH::Shape>(record.compound.GetPtr()), CollisionShape3D::isSolid(*record.compound), held);
}

JPH::RefConst<JPH::Shape> Simulation::getJoltShape(const Record& record) const {
    const JPH::RefConst<JPH::Shape> base = record.compound != nullptr ? JPH::RefConst<JPH::Shape>(record.compound.GetPtr()) : JPH::RefConst<JPH::Shape>(&CollisionShape3D::of(*record.shape));
    if (!record.centerOfMass) {
        return base;
    }

    const JPH::Vec3 offset = Converter::toJolt(*record.centerOfMass) - base->GetCenterOfMass();
    JPH::OffsetCenterOfMassShapeSettings settings(offset, base);
    settings.SetEmbedded();
    return settings.Create().Get();
}

// A shape without a volume has no mass, and only static and kinematic bodies take one, which never use their mass, so their motion takes the mass that was set or a mass of one kilogram that Jolt needs.
JPH::MassProperties Simulation::getMass(const Record& record, const JPH::Shape& shape) {
    if (!CollisionShape3D::isSolid(shape)) {
        JPH::MassProperties properties;
        properties.mMass = record.mass.value_or(1.0F);
        properties.mInertia = JPH::Mat44::sScale(record.inertia ? Converter::toJolt(*record.inertia) : JPH::Vec3::sReplicate(properties.mMass));
        return properties;
    }

    JPH::MassProperties properties = shape.GetMassProperties();
    if (record.mass) {
        properties.ScaleToMass(*record.mass);
    }

    if (record.inertia) {
        properties.mInertia = JPH::Mat44::sScale(Converter::toJolt(*record.inertia));
    }

    return properties;
}

// A change to how a body moves wakes it, so a sleeping body reacts to it at once.
void Simulation::wake(BodyId id) {
    const JPH::Body& body = getBody(id);
    if (!body.IsStatic() && body.IsInBroadPhase()) {
        system.GetBodyInterfaceNoLock().ActivateBody(body.GetID());
    }
}

void Simulation::applyMass(BodyId id) {
    JPH::Body& body = getBody(id);
    if (!body.IsDynamic()) {
        return;
    }

    JPH::MotionProperties& motion = *body.GetMotionProperties();
    motion.SetMassProperties(motion.GetAllowedDOFs(), getMass(getRecord(id), *body.GetShape()));
    motion.SetLinearVelocityClamped(motion.GetLinearVelocity());
    motion.SetAngularVelocityClamped(motion.GetAngularVelocity());
    wake(id);
}

void Simulation::applyShape(BodyId id) {
    system.GetBodyInterfaceNoLock().SetShape(Converter::toJoltBody(id), getJoltShape(getRecord(id)), false, activationOf(id));
    applyMass(id);
}

// The built-in backend reads no struct of a plugin, so it refuses the ones that their writers mark as required.
std::optional<Simulation::BodyId> Simulation::addBody(const Body::Options& options) {
    core::ContractChain::requireKnown(options.next, {}, Simulation3DClient::kName, "addBody");
    Record record;
    takeShape(record, options.shape);
    record.mass = options.mass;
    record.inertia = options.inertia;
    record.centerOfMass = options.centerOfMass;

    const JPH::RefConst<JPH::Shape> shape = getJoltShape(record);
    const bool moving = options.type != Body::Type::Static;
    JPH::BodyCreationSettings creation(shape, Converter::toJolt(options.position), Converter::toJolt(options.rotation), toJolt(options.type), layers.getLayer(options.filter, partOf(options.type, options.sensor)));
    creation.mAllowDynamicOrKinematic = true;
    creation.mLinearVelocity = Converter::toJolt(options.linearVelocity);
    creation.mAngularVelocity = Converter::toJolt(options.angularVelocity);
    creation.mMotionQuality = options.motionQuality == Body::MotionQuality::LinearCast ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete;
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
    creation.mMassPropertiesOverride = getMass(record, *shape);

    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    JPH::Body* body = interface.CreateBody(creation);
    if (body == nullptr) {
        return std::nullopt;
    }

    BodyEvents3D::set(*body, options.events);
    Materials::setRule(*body, Body::Material::Friction, options.frictionCombine);
    Materials::setRule(*body, Body::Material::Restitution, options.restitutionCombine);
    const BodyId id = Converter::fromJoltBody(body->GetID());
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
void Simulation::destroyBody(BodyId id) {
    const std::optional<JPH::AABox> reach = getReach(id);
    recorder.removeBody(id);
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    const JPH::BodyID body = Converter::toJoltBody(id);
    if (interface.IsAdded(body)) {
        interface.RemoveBody(body);
    }

    joints.destroyJointsOf(id);
    interface.DestroyBody(body);
    getRecord(id) = {};
    wakeInside(reach);
}

Body::Type Simulation::getBodyType(BodyId id) const {
    switch (getBody(id).GetMotionType()) {
    case JPH::EMotionType::Static:
        return Body::Type::Static;
    case JPH::EMotionType::Kinematic:
        return Body::Type::Kinematic;
    case JPH::EMotionType::Dynamic:
        break;
    }

    return Body::Type::Dynamic;
}

// A body that stops moving joins the bodies that never move in the broad phase, and one that starts moving leaves them.
void Simulation::setBodyType(BodyId id, Body::Type value) {
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    const JPH::BodyID body = Converter::toJoltBody(id);
    const bool moving = value != Body::Type::Static;
    if (!moving) {
        interface.SetLinearAndAngularVelocity(body, JPH::Vec3::sZero(), JPH::Vec3::sZero());
    }

    interface.SetMotionType(body, toJolt(value), moving ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
    applyLayer(id, getBodyFilter(id));
    applyMass(id);
}

Body::MotionQuality Simulation::getMotionQuality(BodyId id) const {
    return getBody(id).GetMotionPropertiesUnchecked()->GetMotionQuality() == JPH::EMotionQuality::LinearCast ? Body::MotionQuality::LinearCast : Body::MotionQuality::Discrete;
}

void Simulation::setMotionQuality(BodyId id, Body::MotionQuality value) {
    system.GetBodyInterfaceNoLock().SetMotionQuality(Converter::toJoltBody(id), value == Body::MotionQuality::LinearCast ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete);
}

Body::MotionLocks Simulation::getMotionLocks(BodyId id) const {
    return fromJolt(getBody(id).GetMotionPropertiesUnchecked()->GetAllowedDOFs());
}

// The locks live with the mass of a body, since a locked axis takes no inertia.
void Simulation::setMotionLocks(BodyId id, const Body::MotionLocks& value) {
    JPH::Body& body = getBody(id);
    JPH::MotionProperties& motion = *body.GetMotionPropertiesUnchecked();
    motion.SetMassProperties(toJolt(value), getMass(getRecord(id), *body.GetShape()));
    motion.SetLinearVelocityClamped(motion.GetLinearVelocity());
    motion.SetAngularVelocityClamped(motion.GetAngularVelocity());
    wake(id);
}

Body::Transform Simulation::getBodyTransform(BodyId id) const {
    const JPH::Body& body = getBody(id);
    return {.position = Converter::fromJolt(body.GetPosition()), .rotation = Converter::fromJolt(body.GetRotation())};
}

// A body that the app places again where it stands changes nothing for the bodies around it, which stay asleep.
void Simulation::placeBody(BodyId id, const JPH::RVec3& position, const JPH::Quat& rotation) {
    const JPH::Body& body = getBody(id);
    const std::optional<JPH::AABox> before = getReach(id);
    const JPH::RMat44 place = body.GetCenterOfMassTransform();
    system.GetBodyInterfaceNoLock().SetPositionAndRotation(body.GetID(), position, rotation, activationOf(id));
    if (body.GetCenterOfMassTransform() != place) {
        wakeAround(id, before);
    }
}

void Simulation::setBodyTransform(BodyId id, const Body::Transform& value) {
    placeBody(id, Converter::toJolt(value.position), Converter::toJolt(value.rotation));
}

void Simulation::moveBody(BodyId id, const Body::Transform& target, float seconds) {
    system.GetBodyInterfaceNoLock().MoveKinematic(Converter::toJoltBody(id), Converter::toJolt(target.position), Converter::toJolt(target.rotation), seconds);
}

void Simulation::readBodyTransforms(std::span<const BodyId> ids, std::span<float> values) const {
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

void Simulation::writeBodyTransforms(std::span<const BodyId> ids, std::span<const float> values) {
    for (std::size_t index = 0; index < ids.size(); ++index) {
        const std::span<const float> source = values.subspan(index * 7, 7);
        placeBody(ids[index], JPH::RVec3(source[0], source[1], source[2]), JPH::Quat(source[3], source[4], source[5], source[6]).Normalized());
    }
}

math::Vec3 Simulation::getBodyVector(BodyId id, Body::Vector which) const {
    const JPH::Body& body = getBody(id);
    switch (which) {
    case Body::Vector::LinearVelocity:
        return Converter::fromJolt(body.GetLinearVelocity());
    case Body::Vector::AngularVelocity:
        return Converter::fromJolt(body.GetAngularVelocity());
    case Body::Vector::CenterOfMass:
        return Converter::fromJolt(body.GetShape()->GetCenterOfMass());
    case Body::Vector::Inertia: {
        const JPH::Mat44 inertia = getMass(getRecord(id), *body.GetShape()).mInertia;
        return {inertia(0, 0), inertia(1, 1), inertia(2, 2)};
    }
    case Body::Vector::WorldCenter:
        break;
    }

    return Converter::fromJolt(body.GetCenterOfMassPosition());
}

void Simulation::setBodyVector(BodyId id, Body::Vector which, math::Vec3 value) {
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    switch (which) {
    case Body::Vector::LinearVelocity:
        interface.SetLinearVelocity(Converter::toJoltBody(id), Converter::toJolt(value));
        return;
    case Body::Vector::AngularVelocity:
        interface.SetAngularVelocity(Converter::toJoltBody(id), Converter::toJolt(value));
        return;
    case Body::Vector::CenterOfMass:
        getRecord(id).centerOfMass = value;
        applyShape(id);
        return;
    case Body::Vector::Inertia:
        getRecord(id).inertia = value;
        applyMass(id);
        return;
    case Body::Vector::WorldCenter:
        break;
    }
}

float Simulation::getBodyValue(BodyId id, Body::Value which) const {
    const JPH::Body& body = getBody(id);
    const JPH::MotionProperties& motion = *body.GetMotionPropertiesUnchecked();
    switch (which) {
    case Body::Value::Mass:
        return CollisionShape3D::isSolid(*body.GetShape()) || getRecord(id).mass ? getMass(getRecord(id), *body.GetShape()).mMass : 0.0F;
    case Body::Value::LinearDamping:
        return motion.GetLinearDamping();
    case Body::Value::AngularDamping:
        return motion.GetAngularDamping();
    case Body::Value::GravityScale:
        return motion.GetGravityFactor();
    case Body::Value::MaxLinearSpeed:
        return motion.GetMaxLinearVelocity();
    case Body::Value::MaxAngularSpeed:
        return motion.GetMaxAngularVelocity();
    case Body::Value::Friction:
        return body.GetFriction();
    case Body::Value::Restitution:
        break;
    }

    return body.GetRestitution();
}

void Simulation::setBodyValue(BodyId id, Body::Value which, float value) {
    JPH::Body& body = getBody(id);
    JPH::MotionProperties& motion = *body.GetMotionPropertiesUnchecked();
    switch (which) {
    case Body::Value::Mass:
        getRecord(id).mass = value;
        applyMass(id);
        return;
    case Body::Value::LinearDamping:
        motion.SetLinearDamping(value);
        return;
    case Body::Value::AngularDamping:
        motion.SetAngularDamping(value);
        return;
    case Body::Value::GravityScale:
        motion.SetGravityFactor(value);
        wake(id);
        return;
    case Body::Value::MaxLinearSpeed:
        motion.SetMaxLinearVelocity(value);
        return;
    case Body::Value::MaxAngularSpeed:
        motion.SetMaxAngularVelocity(value);
        return;
    case Body::Value::Friction:
        body.SetFriction(value);
        return;
    case Body::Value::Restitution:
        body.SetRestitution(value);
        return;
    }
}

bool Simulation::hasBodyFlag(BodyId id, Body::Flag which) const {
    const JPH::Body& body = getBody(id);
    switch (which) {
    case Body::Flag::SleepEnabled:
        return body.GetAllowSleeping();
    case Body::Flag::Awake:
        return body.IsActive();
    case Body::Flag::Sensor:
        return body.IsSensor();
    case Body::Flag::CollideWithStatic:
        return body.GetCollideKinematicVsNonDynamic();
    case Body::Flag::EnhancedInternalEdgeRemoval:
        return body.GetEnhancedInternalEdgeRemoval();
    case Body::Flag::Enabled:
        break;
    }

    return body.IsInBroadPhase();
}

// Waking or sending to sleep acts only on a moving body in the simulation, since a static body never sleeps nor wakes and a body that is not enabled takes no part.
void Simulation::setBodyFlag(BodyId id, Body::Flag which, bool value) {
    JPH::Body& body = getBody(id);
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    switch (which) {
    case Body::Flag::SleepEnabled:
        body.SetAllowSleeping(value);
        return;
    case Body::Flag::Awake:
        if (body.IsStatic() || !body.IsInBroadPhase()) {
            return;
        }

        if (value) {
            interface.ActivateBody(body.GetID());
        } else {
            interface.DeactivateBody(body.GetID());
        }

        return;
    case Body::Flag::Sensor: {
        const std::optional<JPH::AABox> before = getReach(id);
        body.SetIsSensor(value);
        applyLayer(id, getBodyFilter(id));
        wake(id);
        wakeAround(id, before);
        return;
    }
    case Body::Flag::CollideWithStatic:
        body.SetCollideKinematicVsNonDynamic(value);
        return;
    case Body::Flag::EnhancedInternalEdgeRemoval:
        body.SetEnhancedInternalEdgeRemoval(value);
        return;
    case Body::Flag::Enabled: {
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

Body::CombineRule Simulation::getCombineRule(BodyId id, Body::Material which) const {
    return Materials::getRule(getBody(id), which);
}

void Simulation::setCombineRule(BodyId id, Body::Material which, Body::CombineRule value) {
    Materials::setRule(getBody(id), which, value);
}

void Simulation::resetMass(BodyId id) {
    Record& record = getRecord(id);
    record.mass.reset();
    record.inertia.reset();
    record.centerOfMass.reset();
    applyShape(id);
}

math::Vec3 Simulation::getVelocityAt(BodyId id, math::Vec3 point) const {
    return Converter::fromJolt(getBody(id).GetPointVelocity(Converter::toJolt(point)));
}

math::Mat3 Simulation::getBodyInverseInertia(BodyId id) const {
    const JPH::Mat44 inverse = getBody(id).GetInverseInertia();
    return math::Mat3::fromColumns(Converter::fromJolt(inverse.GetColumn3(0)), Converter::fromJolt(inverse.GetColumn3(1)), Converter::fromJolt(inverse.GetColumn3(2)));
}

// A force and a torque act in the next step, so a body that is not enabled takes none, while an impulse changes the velocity that it keeps.
void Simulation::pushBody(BodyId id, Body::Push which, math::Vec3 value, std::optional<math::Vec3> point, bool wake) {
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    const JPH::BodyID body = Converter::toJoltBody(id);
    const JPH::Vec3 amount = Converter::toJolt(value);
    const JPH::EActivation activation = wake && interface.IsAdded(body) ? JPH::EActivation::Activate : JPH::EActivation::DontActivate;
    switch (which) {
    case Body::Push::Force:
        if (point) {
            interface.AddForce(body, amount, Converter::toJolt(*point), activation);
        } else {
            interface.AddForce(body, amount, activation);
        }

        return;
    case Body::Push::Impulse:
        if (point) {
            interface.AddImpulse(body, amount, Converter::toJolt(*point));
        } else {
            interface.AddImpulse(body, amount);
        }

        return;
    case Body::Push::Torque:
        interface.AddTorque(body, amount, activation);
        return;
    case Body::Push::AngularImpulse:
        interface.AddAngularImpulse(body, amount);
        return;
    }
}

// The body interface of Jolt wakes a body that floats and starts its sleep timer again, so water that does not wake floats an awake body through the body itself.
bool Simulation::applyBuoyancy(BodyId id, const Body::Water& water, math::Vec3 gravity, float deltaSeconds, bool wake) {
    const JPH::RVec3 surface = Converter::toJolt(water.surface);
    const JPH::Vec3 normal = Converter::toJolt(water.normal);
    const JPH::Vec3 flow = Converter::toJolt(water.flow);
    const JPH::Vec3 pull = Converter::toJolt(gravity);
    JPH::Body& body = getBody(id);
    if (!body.IsInBroadPhase()) {
        return false;
    }

    if (wake) {
        return system.GetBodyInterfaceNoLock().ApplyBuoyancyImpulse(Converter::toJoltBody(id), surface, normal, water.buoyancy, water.linearDrag, water.angularDrag, flow, pull, deltaSeconds);
    }

    return body.IsActive() && body.ApplyBuoyancyImpulse(surface, normal, water.buoyancy, water.linearDrag, water.angularDrag, flow, pull, deltaSeconds);
}

Simulation::Forces Simulation::takeBodyForces(BodyId id) {
    JPH::Body& body = getBody(id);
    const Forces forces{.force = Converter::fromJolt(body.GetAccumulatedForce()), .torque = Converter::fromJolt(body.GetAccumulatedTorque())};
    body.ResetForce();
    body.ResetTorque();
    return forces;
}

void Simulation::addIgnoredPair(BodyId first, BodyId second) {
    contacts.addPair(first, second);
}

void Simulation::removeIgnoredPair(BodyId first, BodyId second) {
    contacts.removePair(first, second);
}

void Simulation::readJointRows(BodyId body, std::vector<JointRow>& rows) const {
    joints.readRows(body, rows);
}

void Simulation::markJointSolved(JointId id, const Forces& load) {
    joints.markSolved(id, load);
}

math::Box3D Simulation::getBodyBounds(BodyId id) const {
    return Converter::fromJolt(getBody(id).GetWorldSpaceBounds());
}

Layers::Part Simulation::partOf(Body::Type type, bool sensor) noexcept {
    if (sensor) {
        return Layers::Part::Sensor;
    }

    return type == Body::Type::Static ? Layers::Part::Static : Layers::Part::Moving;
}

void Simulation::applyLayer(BodyId id, const CollisionFilter& filter) {
    const JPH::Body& body = getBody(id);
    const JPH::ObjectLayer layer = layers.getLayer(filter, partOf(getBodyType(id), body.IsSensor()));
    system.GetBodyInterfaceNoLock().SetObjectLayer(body.GetID(), layer);
}

Body::Events Simulation::getBodyEvents(BodyId id) const {
    return BodyEvents3D::get(getBody(id).GetUserData());
}

void Simulation::setBodyEvents(BodyId id, const Body::Events& value) {
    BodyEvents3D::set(getBody(id), value);
}

CollisionFilter Simulation::getBodyFilter(BodyId id) const {
    return layers.getFilter(getBody(id).GetObjectLayer());
}

void Simulation::setBodyFilter(BodyId id, const CollisionFilter& value) {
    const std::optional<JPH::AABox> before = getReach(id);
    applyLayer(id, value);
    wake(id);
    wakeAround(id, before);
}

std::shared_ptr<const physics3d::CollisionShape3D> Simulation::getBodyShape(BodyId id) const {
    return getRecord(id).shape;
}

void Simulation::setBodyShape(BodyId id, const std::shared_ptr<const physics3d::CollisionShape3D>& value, const std::optional<math::Box3D>& changed) {
    const std::optional<JPH::AABox> before = getReach(id);
    takeShape(getRecord(id), value);
    applyShape(id);
    if (!changed) {
        wakeAround(id, before);
    } else if (before) {
        wakeInside(getPartReach(id, *changed));
    }
}

std::size_t Simulation::getChildCount(BodyId id) const {
    return getRecord(id).compound->GetNumSubShapes();
}

// Jolt keeps the children of a compound around its center of mass, which moves as children change, so the body keeps where its shape is in the world.
void Simulation::changeCompound(BodyId id, JPH::Vec3 previousCenter) {
    const std::optional<JPH::AABox> before = getReach(id);
    Record& record = getRecord(id);
    record.compound->AdjustCenterOfMass();
    record.shape = makeCompoundShape(record);
    if (record.centerOfMass) {
        applyShape(id);
    } else {
        system.GetBodyInterfaceNoLock().NotifyShapeChanged(Converter::toJoltBody(id), previousCenter, false, activationOf(id));
        applyMass(id);
    }

    wakeAround(id, before);
}

std::size_t Simulation::addChild(BodyId id, const physics3d::CollisionShape3D::Child& child) {
    Record& record = getRecord(id);
    const JPH::Vec3 previousCenter = record.compound->GetCenterOfMass();
    const JPH::uint index = record.compound->AddShape(Converter::toJolt(child.position), Converter::toJolt(child.rotation), &CollisionShape3D::of(*child.shape));
    record.children.push_back(child);
    changeCompound(id, previousCenter);
    return index;
}

void Simulation::removeChild(BodyId id, std::size_t index) {
    Record& record = getRecord(id);
    const JPH::Vec3 previousCenter = record.compound->GetCenterOfMass();
    record.compound->RemoveShape(static_cast<JPH::uint>(index));
    record.children.erase(record.children.begin() + static_cast<std::ptrdiff_t>(index));
    changeCompound(id, previousCenter);
}

void Simulation::setChildTransform(BodyId id, std::size_t index, const Body::Transform& value) {
    Record& record = getRecord(id);
    const JPH::Vec3 previousCenter = record.compound->GetCenterOfMass();
    record.compound->ModifyShape(static_cast<JPH::uint>(index), Converter::toJolt(value.position), Converter::toJolt(value.rotation));
    record.children[index].position = value.position;
    record.children[index].rotation = value.rotation;
    changeCompound(id, previousCenter);
}

std::optional<Simulation::SoftBodyId> Simulation::addSoftBody(const SoftBody3D::Options& options) {
    return softBodies.add(options);
}

void Simulation::destroySoftBody(SoftBodyId id) {
    const std::optional<JPH::AABox> reach = getReach(id);
    softBodies.destroy(id);
    wakeInside(reach);
}

bool Simulation::isSoftBodyValid(SoftBodyId id) const noexcept {
    return softBodies.isValid(id);
}

std::shared_ptr<const physics3d::SoftBodyShape3D> Simulation::getSoftBodyShape(SoftBodyId id) const {
    return softBodies.getShape(id);
}

math::Box3D Simulation::getSoftBodyBounds(SoftBodyId id) const {
    return softBodies.getBounds(id);
}

bool Simulation::isSoftBodyAwake(SoftBodyId id) const {
    return softBodies.isAwake(id);
}

void Simulation::setSoftBodyAwake(SoftBodyId id, bool value) {
    softBodies.setAwake(id, value);
}

int Simulation::getSoftBodyIterations(SoftBodyId id) const {
    return softBodies.getIterations(id);
}

void Simulation::setSoftBodyIterations(SoftBodyId id, int value) {
    softBodies.setIterations(id, value);
}

float Simulation::getSoftBodyValue(SoftBodyId id, SoftBody3D::Value which) const {
    return softBodies.getValue(id, which);
}

void Simulation::setSoftBodyValue(SoftBodyId id, SoftBody3D::Value which, float value) {
    softBodies.setValue(id, which, value);
}

CollisionFilter Simulation::getSoftBodyFilter(SoftBodyId id) const {
    return softBodies.getFilter(id);
}

void Simulation::setSoftBodyFilter(SoftBodyId id, const CollisionFilter& value) {
    const std::optional<JPH::AABox> before = getReach(id);
    softBodies.setFilter(id, value);
    wakeInside(before);
}

void Simulation::readSoftBodyVertices(SoftBodyId id, SoftBody3D::VertexData which, std::span<float> values) const {
    softBodies.readVertices(id, which, values);
}

void Simulation::writeSoftBodyVelocities(SoftBodyId id, std::span<const float> values) {
    softBodies.writeVelocities(id, values);
}

bool Simulation::isSoftBodyVertexPinned(SoftBodyId id, std::uint32_t vertex) const {
    return softBodies.isPinned(id, vertex);
}

void Simulation::setSoftBodyVertexPinned(SoftBodyId id, std::uint32_t vertex, bool value) {
    softBodies.setPinned(id, vertex, value);
}

void Simulation::moveSoftBodyVertex(SoftBodyId id, std::uint32_t vertex, math::Vec3 target, float seconds) {
    softBodies.moveVertex(id, vertex, target, seconds);
}

void Simulation::blowSoftBody(SoftBodyId id, math::Vec3 air, float drag, bool acceleration, float deltaSeconds) {
    softBodies.blow(id, air, drag, acceleration, deltaSeconds);
}

void Simulation::skinSoftBody(SoftBodyId id, std::span<const math::Mat4> matrices, bool hard) {
    softBodies.skin(id, matrices, hard);
}

void Simulation::collectSoftBodies(const math::Box3D& box, std::uint32_t mask, std::vector<SoftBodyId>& ids) const {
    softBodies.collect(box, mask, ids);
}

void Simulation::collectActiveBodies(std::vector<BodyId>& ids) const {
    ids.clear();
    const JPH::uint count = system.GetNumActiveBodies(JPH::EBodyType::RigidBody);
    const JPH::BodyID* active = system.GetActiveBodiesUnsafe(JPH::EBodyType::RigidBody);
    for (JPH::uint index = 0; index < count; ++index) {
        ids.push_back(Converter::fromJoltBody(active[index]));
    }
}

void Simulation::collectBodies(std::vector<BodyId>& ids) const {
    ids.clear();
    system.GetBodies(layoutBodies);
    const JPH::BodyLockInterfaceNoLock& locks = system.GetBodyLockInterfaceNoLock();
    for (const JPH::BodyID& id : layoutBodies) {
        const JPH::Body* body = locks.TryGetBody(id);
        if (body != nullptr && !body->IsSoftBody()) {
            ids.push_back(Converter::fromJoltBody(id));
        }
    }
}

void Simulation::collectJoints(std::vector<JointId>& ids) const {
    joints.collect(ids);
}

std::unique_ptr<CharacterMotion3D> Simulation::createCharacter(const Character3D::Options& options) {
    return std::make_unique<VirtualCharacter3D>(*this, allocator, characters, options);
}

std::unique_ptr<RigidCharacterMotion3D> Simulation::createRigidCharacter(const RigidCharacter3D::Options& options) {
    return std::make_unique<DynamicCharacter3D>(*this, options);
}

std::unique_ptr<WheeledVehicleMotion3D> Simulation::createWheeledVehicle(BodyId chassis, const WheeledVehicle3D::Options& options) {
    auto motion = std::make_unique<WheeledConstraint3D>(system, getBody(chassis), options);
    setBodyOwner(chassis, BodyOwner::Vehicle);
    return motion;
}

std::unique_ptr<TrackedVehicleMotion3D> Simulation::createTrackedVehicle(BodyId chassis, const TrackedVehicle3D::Options& options) {
    auto motion = std::make_unique<TrackedConstraint3D>(system, getBody(chassis), options);
    setBodyOwner(chassis, BodyOwner::Vehicle);
    return motion;
}

void Simulation::setBodyOwner(BodyId id, BodyOwner owner) {
    getRecord(id).owner = owner;
}

math::Box3D Simulation::getBounds() const {
    const JPH::AABox bounds = system.GetBroadPhaseQuery().GetBounds();
    if (!bounds.IsValid()) {
        return {.min = {1.0F, 1.0F, 1.0F}, .max = {}};
    }

    return Converter::fromJolt(bounds);
}

std::optional<Simulation::Hit> Simulation::castRay(const math::Ray3D& ray, Collect collect, const QueryFilter& filter) const {
    return queries.castRay(ray, collect, filter);
}

void Simulation::castRayAll(const math::Ray3D& ray, const QueryFilter& filter, std::vector<Hit>& hits) const {
    queries.castRayAll(ray, filter, hits);
}

std::optional<Simulation::Hit> Simulation::castShape(const physics3d::CollisionShape3D& shape, const Body::Transform& start, math::Vec3 motion, Collect collect, const QueryFilter& filter) const {
    return queries.castShape(CollisionShape3D::of(shape), start, motion, collect, filter);
}

void Simulation::castShapeAll(const physics3d::CollisionShape3D& shape, const Body::Transform& start, math::Vec3 motion, const QueryFilter& filter, std::vector<Hit>& hits) const {
    queries.castShapeAll(CollisionShape3D::of(shape), start, motion, filter, hits);
}

void Simulation::collideShape(const physics3d::CollisionShape3D& shape, const Body::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const {
    queries.collideShape(CollisionShape3D::of(shape), transform, filter, hits);
}

void Simulation::collideContacts(const physics3d::CollisionShape3D& shape, const Body::Transform& transform, const QueryFilter& filter, std::vector<Hit>& hits) const {
    queries.collideContacts(CollisionShape3D::of(shape), transform, filter, hits);
}

void Simulation::collidePoint(math::Vec3 point, const QueryFilter& filter, std::vector<BodyId>& bodies) const {
    queries.collidePoint(point, filter, bodies);
}

void Simulation::collideSphere(const math::Sphere3D& sphere, const QueryFilter& filter, std::vector<BodyId>& bodies) const {
    queries.collideSphere(sphere, filter, bodies);
}

void Simulation::overlapBounds(const math::Box3D& box, const QueryFilter& filter, std::vector<BodyId>& bodies) const {
    queries.overlapBounds(box, filter, bodies);
}

Simulation::JointId Simulation::addJoint(Joint::Type type, BodyId first, std::optional<BodyId> second, const Joint::Options& options) {
    return joints.create(type, first, second, options);
}

void Simulation::destroyJoint(JointId id) {
    joints.destroy(id);
}

bool Simulation::isJointValid(JointId id) const noexcept {
    return joints.isValid(id);
}

Joint::Type Simulation::getJointType(JointId id) const {
    return joints.getType(id);
}

std::pair<Simulation::BodyId, std::optional<Simulation::BodyId>> Simulation::getJointBodies(JointId id) const {
    return joints.getBodies(id);
}

bool Simulation::isJointEnabled(JointId id) const {
    return joints.isEnabled(id);
}

void Simulation::setJointEnabled(JointId id, bool value) {
    joints.setEnabled(id, value);
}

int Simulation::getJointPriority(JointId id) const {
    return joints.getPriority(id);
}

void Simulation::setJointPriority(JointId id, int value) {
    joints.setPriority(id, value);
}

Joint::Load Simulation::getJointLoad(JointId id) const {
    return joints.getLoad(id, subStep);
}

float Simulation::getJointValue(JointId id, Joint::Value which) const {
    return joints.getValue(id, which);
}

void Simulation::setJointValue(JointId id, Joint::Value which, float value) {
    joints.setValue(id, which, value);
}

void Simulation::setJointLimits(JointId id, float lower, float upper) {
    joints.setLimits(id, lower, upper);
}

Joint::Spring Simulation::getLimitSpring(JointId id) const {
    return joints.getLimitSpring(id);
}

void Simulation::setLimitSpring(JointId id, const Joint::Spring& value) {
    joints.setLimitSpring(id, value);
}

Joint::Motor Simulation::getJointMotor(JointId id, Joint::MotorSlot slot) const {
    return joints.getMotor(id, slot);
}

void Simulation::setJointMotor(JointId id, Joint::MotorSlot slot, const Joint::Motor& value) {
    joints.setMotor(id, slot, value);
}

math::Quat Simulation::getTargetRotation(JointId id) const {
    return joints.getTargetRotation(id);
}

void Simulation::setTargetRotation(JointId id, const math::Quat& value) {
    joints.setTargetRotation(id, value);
}

math::Vec3 Simulation::getTargetAngularVelocity(JointId id) const {
    return joints.getTargetAngularVelocity(id);
}

void Simulation::setTargetAngularVelocity(JointId id, math::Vec3 value) {
    joints.setTargetAngularVelocity(id, value);
}

Joint::AxisSettings Simulation::getJointAxis(JointId id, Joint::Axis axis) const {
    return joints.getAxis(id, axis);
}

void Simulation::setJointAxis(JointId id, Joint::Axis axis, const Joint::AxisSettings& value) {
    joints.setAxis(id, axis, value);
}

} // namespace haylen::physics3d::jolt
