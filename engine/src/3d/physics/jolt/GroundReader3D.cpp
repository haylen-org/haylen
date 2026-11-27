#include "3d/physics/jolt/GroundReader3D.hpp"

#include "3d/physics/jolt/Converter.hpp"

namespace haylen::physics3d::jolt {

CharacterGround3D::Found GroundReader3D::read(const JPH::CharacterBase& character) {
    CharacterGround3D::Found ground{.position = Converter::fromJolt(character.GetGroundPosition()), .normal = Converter::fromJolt(character.GetGroundNormal()), .velocity = Converter::fromJolt(character.GetGroundVelocity())};
    switch (character.GetGroundState()) {
    case JPH::CharacterBase::EGroundState::OnGround:
        ground.state = CharacterGround3D::State::OnGround;
        break;
    case JPH::CharacterBase::EGroundState::OnSteepGround:
        ground.state = CharacterGround3D::State::OnSteepGround;
        break;
    case JPH::CharacterBase::EGroundState::NotSupported:
        ground.state = CharacterGround3D::State::NotSupported;
        break;
    case JPH::CharacterBase::EGroundState::InAir:
        ground.state = CharacterGround3D::State::InAir;
        break;
    }

    const JPH::BodyID body = character.GetGroundBodyID();
    if (!body.IsInvalid()) {
        ground.body = body.GetIndexAndSequenceNumber();
    }

    return ground;
}

} // namespace haylen::physics3d::jolt
