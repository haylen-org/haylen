#include "3d/physics/jolt/VirtualCharacter3D.hpp"

#include <Jolt/Physics/Body/BodyLockInterface.h>

#include <algorithm>

#include "3d/physics/jolt/CollisionShape3D.hpp"
#include "3d/physics/jolt/Converter3D.hpp"
#include "3d/physics/jolt/GroundReader3D.hpp"
#include "3d/physics/jolt/QueryFilter3D.hpp"

namespace haylen::physics3d::jolt {

// Every contact below the character may hold it, so the slope alone decides whether it stands. Jolt makes the inner body with the character, or none when the physics system is full, which the character tells from the missing id.
VirtualCharacter3D::VirtualCharacter3D(Simulation3D& owner, StepAllocator3D& memory, JPH::CharacterVsCharacterCollisionSimple& others, const Character3D::Options& options) : simulation(owner), system(owner.getSystem()), layers(owner.getLayers()), allocator(memory), characters(others), shape(options.shape), innerFollowsShape(options.innerBody && options.innerShape == nullptr) {
    const std::shared_ptr<const physics3d::CollisionShape3D>& innerShape = options.innerShape != nullptr ? options.innerShape : options.shape;
    JPH::CharacterVirtualSettings settings;
    settings.SetEmbedded();
    settings.mShape = &CollisionShape3D::of(*options.shape);
    settings.mUp = Converter3D::toJolt(options.up);
    settings.mSupportingVolume = JPH::Plane(settings.mUp, -1.0e10F);
    settings.mMaxSlopeAngle = options.maxSlopeAngle;
    settings.mMass = options.mass;
    settings.mMaxStrength = options.strength;
    settings.mCharacterPadding = options.padding;
    settings.mPenetrationRecoverySpeed = options.recoverySpeed;
    settings.mPredictiveContactDistance = options.predictiveDistance;
    if (options.innerBody) {
        settings.mInnerBodyShape = &CollisionShape3D::of(*innerShape);
        settings.mInnerBodyLayer = owner.getLayers().getLayer({.category = options.category, .mask = options.mask, .group = 0}, Layers3D::Part::Moving);
    }

    const JPH::Ref<JPH::CharacterVirtual> made = new JPH::CharacterVirtual(&settings, Converter3D::toJolt(options.position), Converter3D::toJolt(options.rotation), &system);
    character = made;
    const JPH::BodyID inner = character->GetInnerBodyID();
    if (!inner.IsInvalid()) {
        simulation.adoptCharacterBody(inner, innerShape, std::nullopt);
        JPH::BodyLockWrite lock(system.GetBodyLockInterfaceNoLock(), inner);
        InnerBodies3D::mark(lock.GetBody());
    }

    character->SetCharacterVsCharacterCollision(&characters);
    characters.Add(character);
    simulation.joinCharacter(*this);
    configure(options);
    refreshContacts();
}

VirtualCharacter3D::~VirtualCharacter3D() {
    simulation.leaveCharacter(*this);
    characters.Remove(character);
    const JPH::BodyID inner = character->GetInnerBodyID();
    if (!inner.IsInvalid()) {
        simulation.releaseCharacterBody(Converter3D::fromJoltBody(inner));
    }
}

std::optional<std::uint64_t> VirtualCharacter3D::getBodyId() const {
    const JPH::BodyID inner = character->GetInnerBodyID();
    return inner.IsInvalid() ? std::nullopt : std::optional(Converter3D::fromJoltBody(inner));
}

void VirtualCharacter3D::configure(const Character3D::Options& value) {
    const JPH::Vec3 up = Converter3D::toJolt(value.up);
    character->SetUp(up);
    character->SetSupportingVolume(JPH::Plane(up, -1.0e10F));
    character->SetMaxSlopeAngle(value.maxSlopeAngle);
    character->SetMass(value.mass);
    character->SetMaxStrength(value.strength);
    character->SetPenetrationRecoverySpeed(value.recoverySpeed);
    mask = value.mask;
    stepHeight = value.stepHeight;
    floorDistance = value.floorDistance;
    padding = value.padding;
}

void VirtualCharacter3D::saveState(JPH::StreamOut& stream) const {
    stream.Write(character->GetPosition());
    stream.Write(character->GetRotation());
    stream.Write(character->GetLinearVelocity());
}

void VirtualCharacter3D::restoreState(JPH::StreamIn& stream) {
    JPH::RVec3 position;
    JPH::Quat rotation;
    JPH::Vec3 velocity;
    stream.Read(position);
    stream.Read(rotation);
    stream.Read(velocity);
    character->SetPosition(position);
    character->SetRotation(rotation);
    character->SetLinearVelocity(velocity);
    refreshContacts();
}

void VirtualCharacter3D::refreshContacts() {
    const QueryFilter3D layerFilter(layers, mask, false);
    character->RefreshContacts({}, layerFilter, innerBodies, {}, allocator);
}

// Only a character that stood on ground it can climb sticks to the floor. Jolt counts a wall or a ceiling that a character touches as ground too, from which a character that jumped would drop onto the floor within one step.
math::Vec3 VirtualCharacter3D::move(math::Vec3 velocity, math::Vec3 gravity, float deltaSeconds) {
    const JPH::Vec3 up = character->GetUp();
    JPH::CharacterVirtual::ExtendedUpdateSettings update;
    const bool stood = character->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround;
    update.mStickToFloorStepDown = stood ? -up * floorDistance : JPH::Vec3::sZero();
    update.mWalkStairsStepUp = up * stepHeight;
    const QueryFilter3D layerFilter(layers, mask, false);
    const JPH::RVec3 from = character->GetPosition();
    character->SetLinearVelocity(Converter3D::toJolt(velocity));
    character->ExtendedUpdate(deltaSeconds, Converter3D::toJolt(gravity), update, {}, layerFilter, innerBodies, {}, allocator);
    character->SetLinearVelocity(readKeptVelocity(from, deltaSeconds));
    return Converter3D::fromJolt(character->GetLinearVelocity());
}

// Jolt leaves the velocity of a character as it was given. A wall takes the sideways part toward it and a ceiling the part that rises, each down to the speed that the character reached that way, so a character that arrives in this step or steps up a stair keeps what it made of it. A dynamic body beside the character takes nothing, since the character goes on pushing it.
JPH::Vec3 VirtualCharacter3D::readKeptVelocity(JPH::RVec3Arg from, float deltaSeconds) const {
    const JPH::Vec3 up = character->GetUp();
    const JPH::Vec3 made = JPH::Vec3(character->GetPosition() - from) / deltaSeconds;
    JPH::Vec3 kept = character->GetLinearVelocity();
    // clang-format off
    const auto limit = [&](JPH::Vec3Arg toward, JPH::Vec3Arg contact) {
        const float wanted = (kept - contact).Dot(toward);
        const float reached = std::max((made - contact).Dot(toward), 0.0F);
        if (wanted > reached) {
            kept -= toward * (wanted - reached);
        }
    };
    // clang-format on

    for (const JPH::CharacterContact& contact : character->GetActiveContacts()) {
        if (!contact.mHadCollision || contact.mWasDiscarded || contact.mSurfaceNormal.Dot(up) >= character->GetCosMaxSlopeAngle()) {
            continue;
        }

        const float rise = contact.mContactNormal.Dot(up);
        const JPH::Vec3 sideways = contact.mContactNormal - up * rise;
        if (sideways.LengthSq() > kFlat && contact.mMotionTypeB != JPH::EMotionType::Dynamic) {
            limit(-sideways.Normalized(), contact.mLinearVelocity);
        }

        if (rise < -kCeiling) {
            limit(up, contact.mLinearVelocity);
        }
    }

    return kept;
}

void VirtualCharacter3D::refreshGround() {
    character->UpdateGroundVelocity();
}

Body3D::Transform VirtualCharacter3D::getTransform() const {
    return {.position = Converter3D::fromJolt(character->GetPosition()), .rotation = Converter3D::fromJolt(character->GetRotation())};
}

void VirtualCharacter3D::setTransform(const Body3D::Transform& value) {
    character->SetPosition(Converter3D::toJolt(value.position));
    character->SetRotation(Converter3D::toJolt(value.rotation));
    refreshContacts();
}

CharacterGround3D::Found VirtualCharacter3D::getGround() const {
    return GroundReader3D::read(*character);
}

// The new shape may overlap the geometry by a little more than the padding, which the next move resolves, as standing up from a crouch next to a wall does.
bool VirtualCharacter3D::setShape(const std::shared_ptr<const physics3d::CollisionShape3D>& value) {
    const QueryFilter3D layerFilter(layers, mask, false);
    if (!character->SetShape(&CollisionShape3D::of(*value), 1.5F * padding, {}, layerFilter, innerBodies, {}, allocator)) {
        return false;
    }

    shape = value;
    const std::optional<std::uint64_t> inner = getBodyId();
    if (innerFollowsShape && inner) {
        character->SetInnerBodyShape(&CollisionShape3D::of(*value));
        simulation.setCharacterBodyShape(*inner, value);
    }

    return true;
}

} // namespace haylen::physics3d::jolt
