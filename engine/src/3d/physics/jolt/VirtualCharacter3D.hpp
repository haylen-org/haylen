#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/StateRecorder.h>

#include <cstdint>
#include <memory>
#include <optional>

#include "3d/physics/jolt/InnerBodies3D.hpp"
#include "3d/physics/jolt/Layers3D.hpp"
#include "3d/physics/jolt/Simulation3D.hpp"
#include "3d/physics/jolt/StepAllocator3D.hpp"
#include "haylen/3d/physics/CharacterMotion3D.hpp"

namespace haylen::physics3d::jolt {

// The motion of a character by a virtual character of Jolt, which moves by the collision of its shape between the steps, in the temporary memory of the world, and joins the characters that block each other. Its inner body is a kinematic body of the simulation that Jolt moves with it, which the queries of virtual characters skip, since they meet each other as characters.
class VirtualCharacter3D final : public CharacterMotion3D {
  public:
    VirtualCharacter3D(Simulation3D& owner, StepAllocator3D& memory, JPH::CharacterVsCharacterCollisionSimple& others, const Character3D::Options& options);
    ~VirtualCharacter3D() override;

    VirtualCharacter3D(const VirtualCharacter3D&) = delete;
    VirtualCharacter3D& operator=(const VirtualCharacter3D&) = delete;

    [[nodiscard]] math::Vec3 move(math::Vec3 velocity, math::Vec3 gravity, float deltaSeconds) override;
    void refreshGround() override;
    [[nodiscard]] Body3D::Transform getTransform() const override;
    void setTransform(const Body3D::Transform& value) override;
    [[nodiscard]] CharacterGround3D::Found getGround() const override;
    [[nodiscard]] bool setShape(const std::shared_ptr<const physics3d::CollisionShape3D>& value, CharacterFit3D fit) override;
    void configure(const Character3D::Options& value) override;
    [[nodiscard]] std::optional<std::uint64_t> getBodyId() const override;

    // Writes where the character stands, how it turns and moves, its ground and what it touches, and takes them back as the last move left them.
    void saveState(JPH::StateRecorder& stream) const;
    void restoreState(JPH::StateRecorder& stream);

  private:
    // Takes from the velocity of the last move what the contacts kept from the way that the character made in it. Ground that the character can climb takes nothing, since the character walks along it at its full speed.
    [[nodiscard]] JPH::Vec3 readKeptVelocity(JPH::RVec3Arg from, float deltaSeconds) const;

    // Finds the contacts of the character again where it stands now, after a teleport.
    void refreshContacts();

    // The squared length below which the sideways part of a normal points nowhere, and how far a normal leans down before its contact is a ceiling.
    static constexpr float kFlat = 1.0e-6F;
    static constexpr float kCeiling = 0.01F;

    Simulation3D& simulation;
    JPH::PhysicsSystem& system;
    const Layers3D& layers;
    StepAllocator3D& allocator;
    JPH::CharacterVsCharacterCollisionSimple& characters;
    std::shared_ptr<const physics3d::CollisionShape3D> shape;
    JPH::Ref<JPH::CharacterVirtual> character;
    InnerBodies3D innerBodies;
    bool innerFollowsShape = false;
    std::uint32_t mask = ~std::uint32_t{0};
    float stepHeight = 0.4F;
    float floorDistance = 0.5F;
    float padding = 0.02F;
};

} // namespace haylen::physics3d::jolt
