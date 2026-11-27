#include "3d/physics/jolt/VirtualCharacter3D.hpp"

#include <Jolt/Physics/Body/BodyLockInterface.h>

#include "3d/physics/jolt/CollisionShape3D.hpp"
#include "3d/physics/jolt/Converter.hpp"
#include "3d/physics/jolt/QueryFilter.hpp"

namespace haylen::physics3d::jolt {

// Every contact below the character may hold it, so the slope alone decides whether it stands. Jolt makes the inner body with the character, or none when the physics system is full, which the character tells from the missing id.
VirtualCharacter3D::VirtualCharacter3D(Simulation& owner, StepAllocator& memory, JPH::CharacterVsCharacterCollisionSimple& others, const Character3D::Options& options) : simulation(owner), system(owner.getSystem()), layers(owner.getLayers()), allocator(memory), characters(others), shape(options.shape), innerFollowsShape(options.innerBody && options.innerShape == nullptr) {
    const std::shared_ptr<const physics3d::CollisionShape3D>& innerShape = options.innerShape != nullptr ? options.innerShape : options.shape;
    JPH::CharacterVirtualSettings settings;
    settings.SetEmbedded();
    settings.mShape = &CollisionShape3D::of(*options.shape);
    settings.mUp = Converter::toJolt(options.up);
    settings.mSupportingVolume = JPH::Plane(settings.mUp, -1.0e10F);
    settings.mMaxSlopeAngle = options.maxSlopeAngle;
    settings.mMass = options.mass;
    settings.mMaxStrength = options.strength;
    settings.mCharacterPadding = options.padding;
    settings.mPenetrationRecoverySpeed = options.recoverySpeed;
    settings.mPredictiveContactDistance = options.predictiveDistance;
    if (options.innerBody) {
        settings.mInnerBodyShape = &CollisionShape3D::of(*innerShape);
        settings.mInnerBodyLayer = owner.getLayers().getLayer({.category = options.category, .mask = options.mask, .group = 0}, Layers::Part::Moving);
    }

    character = new JPH::CharacterVirtual(&settings, Converter::toJolt(options.position), Converter::toJolt(options.rotation), &system);
    const JPH::BodyID inner = character->GetInnerBodyID();
    if (!inner.IsInvalid()) {
        simulation.adoptCharacterBody(inner, innerShape);
        JPH::BodyLockWrite lock(system.GetBodyLockInterfaceNoLock(), inner);
        InnerBodies3D::mark(lock.GetBody());
    }

    character->SetCharacterVsCharacterCollision(&characters);
    characters.Add(character);
    configure(options);
    refreshContacts();
}

VirtualCharacter3D::~VirtualCharacter3D() {
    characters.Remove(character);
    const JPH::BodyID inner = character->GetInnerBodyID();
    if (!inner.IsInvalid()) {
        simulation.releaseCharacterBody(inner.GetIndexAndSequenceNumber());
    }
}

std::optional<std::uint32_t> VirtualCharacter3D::getBodyId() const {
    const JPH::BodyID inner = character->GetInnerBodyID();
    return inner.IsInvalid() ? std::nullopt : std::optional(inner.GetIndexAndSequenceNumber());
}

void VirtualCharacter3D::configure(const Character3D::Options& value) {
    const JPH::Vec3 up = Converter::toJolt(value.up);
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

void VirtualCharacter3D::refreshContacts() {
    const QueryFilter layerFilter(layers, mask, false);
    character->RefreshContacts({}, layerFilter, innerBodies, {}, allocator);
}

math::Vec3 VirtualCharacter3D::move(math::Vec3 velocity, math::Vec3 gravity, float deltaSeconds) {
    const JPH::Vec3 up = character->GetUp();
    JPH::CharacterVirtual::ExtendedUpdateSettings update;
    update.mStickToFloorStepDown = -up * floorDistance;
    update.mWalkStairsStepUp = up * stepHeight;
    const QueryFilter layerFilter(layers, mask, false);
    character->SetLinearVelocity(Converter::toJolt(velocity));
    character->ExtendedUpdate(deltaSeconds, Converter::toJolt(gravity), update, {}, layerFilter, innerBodies, {}, allocator);
    return Converter::fromJolt(character->GetLinearVelocity());
}

void VirtualCharacter3D::refreshGround() {
    character->UpdateGroundVelocity();
}

Body::Transform VirtualCharacter3D::getTransform() const {
    return {.position = Converter::fromJolt(character->GetPosition()), .rotation = Converter::fromJolt(character->GetRotation())};
}

void VirtualCharacter3D::setTransform(const Body::Transform& value) {
    character->SetPosition(Converter::toJolt(value.position));
    character->SetRotation(Converter::toJolt(value.rotation));
    refreshContacts();
}

CharacterMotion3D::Ground VirtualCharacter3D::getGround() const {
    Ground ground{.position = Converter::fromJolt(character->GetGroundPosition()), .normal = Converter::fromJolt(character->GetGroundNormal()), .velocity = Converter::fromJolt(character->GetGroundVelocity())};
    switch (character->GetGroundState()) {
    case JPH::CharacterBase::EGroundState::OnGround:
        ground.state = Character3D::GroundState::OnGround;
        break;
    case JPH::CharacterBase::EGroundState::OnSteepGround:
        ground.state = Character3D::GroundState::OnSteepGround;
        break;
    case JPH::CharacterBase::EGroundState::NotSupported:
        ground.state = Character3D::GroundState::NotSupported;
        break;
    case JPH::CharacterBase::EGroundState::InAir:
        ground.state = Character3D::GroundState::InAir;
        break;
    }

    const JPH::BodyID body = character->GetGroundBodyID();
    if (!body.IsInvalid()) {
        ground.body = body.GetIndexAndSequenceNumber();
    }

    return ground;
}

// The new shape may overlap the geometry by a little more than the padding, which the next move resolves, as standing up from a crouch next to a wall does.
bool VirtualCharacter3D::setShape(const std::shared_ptr<const physics3d::CollisionShape3D>& value) {
    const QueryFilter layerFilter(layers, mask, false);
    if (!character->SetShape(&CollisionShape3D::of(*value), 1.5F * padding, {}, layerFilter, innerBodies, {}, allocator)) {
        return false;
    }

    shape = value;
    const std::optional<std::uint32_t> inner = getBodyId();
    if (innerFollowsShape && inner) {
        character->SetInnerBodyShape(&CollisionShape3D::of(*value));
        simulation.setCharacterBodyShape(*inner, value);
    }

    return true;
}

} // namespace haylen::physics3d::jolt
