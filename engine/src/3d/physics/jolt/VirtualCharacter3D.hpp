#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Core/StreamIn.h>
#include <Jolt/Core/StreamOut.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <cstdint>
#include <memory>
#include <optional>

#include "3d/physics/jolt/InnerBodies3D.hpp"
#include "3d/physics/jolt/Layers.hpp"
#include "3d/physics/jolt/Simulation.hpp"
#include "3d/physics/jolt/StepAllocator.hpp"
#include "haylen/3d/physics/CharacterMotion3D.hpp"

namespace haylen::physics3d::jolt {

// The motion of a character by a virtual character of Jolt, which moves by the collision of its shape between the steps, in the temporary memory of the world, and joins the characters that block each other. Its inner body is a kinematic body of the simulation that Jolt moves with it, which the queries of virtual characters skip, since they meet each other as characters.
class VirtualCharacter3D final : public CharacterMotion3D {
  public:
    VirtualCharacter3D(Simulation& owner, StepAllocator& memory, JPH::CharacterVsCharacterCollisionSimple& others, const Character3D::Options& options);
    ~VirtualCharacter3D() override;

    VirtualCharacter3D(const VirtualCharacter3D&) = delete;
    VirtualCharacter3D& operator=(const VirtualCharacter3D&) = delete;

    [[nodiscard]] math::Vec3 move(math::Vec3 velocity, math::Vec3 gravity, float deltaSeconds) override;
    void refreshGround() override;
    [[nodiscard]] Body::Transform getTransform() const override;
    void setTransform(const Body::Transform& value) override;
    [[nodiscard]] CharacterGround3D::Found getGround() const override;
    [[nodiscard]] bool setShape(const std::shared_ptr<const physics3d::CollisionShape3D>& value) override;
    void configure(const Character3D::Options& value) override;
    [[nodiscard]] std::optional<std::uint32_t> getBodyId() const override;

    // Writes where the character stands, how it turns and how it moves, and takes them back from a saved state with its contacts found again there.
    void saveState(JPH::StreamOut& stream) const;
    void restoreState(JPH::StreamIn& stream);

  private:
    // Finds the contacts of the character again where it stands now, after a teleport.
    void refreshContacts();

    Simulation& simulation;
    JPH::PhysicsSystem& system;
    const Layers& layers;
    StepAllocator& allocator;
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
