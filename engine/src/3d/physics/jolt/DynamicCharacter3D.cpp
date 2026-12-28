#include "3d/physics/jolt/DynamicCharacter3D.hpp"

#include <cfloat>

#include "3d/physics/jolt/CollisionShape3D.hpp"
#include "3d/physics/jolt/Converter3D.hpp"
#include "3d/physics/jolt/GroundReader3D.hpp"
#include "3d/physics/jolt/Layers3D.hpp"

namespace haylen::physics3d::jolt {

// Every contact below the character may hold it, so the slope alone decides whether it stands. The ground slows the velocity that the app gives by the friction of the character at most, whatever the ground is. Jolt makes the body with the character, or none when the physics system is full, which the character tells from the missing id. The calls skip the locks of the bodies, since the thread that steps the world makes them between steps.
DynamicCharacter3D::DynamicCharacter3D(Simulation3D& owner, const RigidCharacter3D::Options& options) : simulation(owner) {
    JPH::CharacterSettings settings;
    settings.SetEmbedded();
    settings.mShape = &CollisionShape3D::of(*options.shape);
    settings.mUp = Converter3D::toJolt(options.up);
    settings.mSupportingVolume = JPH::Plane(settings.mUp, -1.0e10F);
    settings.mMaxSlopeAngle = options.maxSlopeAngle;
    settings.mLayer = owner.getLayers().getLayer({.category = options.category, .mask = options.mask, .group = 0}, Layers3D::Part::Moving);
    settings.mMass = options.mass;
    settings.mFriction = options.friction;
    settings.mGravityFactor = options.gravityScale;
    const JPH::Ref<JPH::Character> made = new JPH::Character(&settings, Converter3D::toJolt(options.position), Converter3D::toJolt(options.rotation), 0, &owner.getSystem());
    character = made;
    if (!hasBody()) {
        return;
    }

    character->AddToPhysicsSystem(JPH::EActivation::Activate, false);
    simulation.adoptCharacterBody(character->GetBodyID(), options.shape, options.mass);
    simulation.setCombineRule(Converter3D::fromJoltBody(character->GetBodyID()), Body3D::Material::Friction, Body3D::CombineRule::Minimum);
    simulation.joinCharacter(*this);
}

// Jolt destroys the body with the character once it left the physics system.
DynamicCharacter3D::~DynamicCharacter3D() {
    if (!hasBody()) {
        return;
    }

    simulation.leaveCharacter(*this);
    simulation.releaseCharacterBody(Converter3D::fromJoltBody(character->GetBodyID()));
    character->RemoveFromPhysicsSystem(false);
}

bool DynamicCharacter3D::hasBody() const noexcept {
    return !character->GetBodyID().IsInvalid();
}

std::optional<std::uint64_t> DynamicCharacter3D::getBodyId() const {
    return hasBody() ? std::optional(Converter3D::fromJoltBody(character->GetBodyID())) : std::nullopt;
}

void DynamicCharacter3D::saveState(JPH::StateRecorder& stream) const {
    character->SaveState(stream);
}

void DynamicCharacter3D::restoreState(JPH::StateRecorder& stream) {
    character->RestoreState(stream);
}

void DynamicCharacter3D::findGround() {
    character->PostSimulation(kGroundDistance, false);
}

math::Vec3 DynamicCharacter3D::getVelocity() const {
    return Converter3D::fromJolt(character->GetLinearVelocity(false));
}

void DynamicCharacter3D::setVelocity(math::Vec3 value) {
    character->SetLinearVelocity(Converter3D::toJolt(value), false);
}

Body3D::Transform DynamicCharacter3D::getTransform() const {
    JPH::RVec3 position;
    JPH::Quat rotation;
    character->GetPositionAndRotation(position, rotation, false);
    return {.position = Converter3D::fromJolt(position), .rotation = Converter3D::fromJolt(rotation)};
}

void DynamicCharacter3D::setTransform(const Body3D::Transform& value) {
    character->SetPositionAndRotation(Converter3D::toJolt(value.position), Converter3D::toJolt(value.rotation), JPH::EActivation::Activate, false);
}

CharacterGround3D::Found DynamicCharacter3D::getGround() const {
    return GroundReader3D::read(*character);
}

bool DynamicCharacter3D::setShape(const std::shared_ptr<const physics3d::CollisionShape3D>& value, CharacterFit3D fit) {
    if (!character->SetShape(&CollisionShape3D::of(*value), fit == CharacterFit3D::Checked ? kShapeOverlap : FLT_MAX, false)) {
        return false;
    }

    simulation.setCharacterBodyShape(Converter3D::fromJoltBody(character->GetBodyID()), value);
    return true;
}

void DynamicCharacter3D::configure(const RigidCharacter3D::Options& value) {
    character->SetUp(Converter3D::toJolt(value.up));
    character->SetMaxSlopeAngle(value.maxSlopeAngle);
}

} // namespace haylen::physics3d::jolt
