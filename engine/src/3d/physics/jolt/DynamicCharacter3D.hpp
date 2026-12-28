#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Character/Character.h>
#include <Jolt/Physics/StateRecorder.h>

#include <cstdint>
#include <memory>
#include <optional>

#include "3d/physics/jolt/Simulation3D.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3D.hpp"

namespace haylen::physics3d::jolt {

// The motion of a rigid character by a character of Jolt, a dynamic body of the simulation with its rotation locked, which the solver moves and which finds the ground under it after each step.
class DynamicCharacter3D final : public RigidCharacterMotion3D {
  public:
    DynamicCharacter3D(Simulation3D& owner, const RigidCharacter3D::Options& options);
    ~DynamicCharacter3D() override;

    DynamicCharacter3D(const DynamicCharacter3D&) = delete;
    DynamicCharacter3D& operator=(const DynamicCharacter3D&) = delete;

    void findGround() override;
    [[nodiscard]] math::Vec3 getVelocity() const override;
    void setVelocity(math::Vec3 value) override;
    [[nodiscard]] Body3D::Transform getTransform() const override;
    void setTransform(const Body3D::Transform& value) override;
    [[nodiscard]] CharacterGround3D::Found getGround() const override;
    [[nodiscard]] bool setShape(const std::shared_ptr<const physics3d::CollisionShape3D>& value, CharacterFit3D fit) override;
    void configure(const RigidCharacter3D::Options& value) override;
    [[nodiscard]] std::optional<std::uint64_t> getBodyId() const override;

    // Writes the ground of the character, whose body the state of the simulation holds, and takes it back as the last step left it.
    void saveState(JPH::StateRecorder& stream) const;
    void restoreState(JPH::StateRecorder& stream);

  private:
    // How far from the character the ground may lie and still hold it, and how deep a new shape may overlap the geometry, in meters.
    static constexpr float kGroundDistance = 0.05F;
    static constexpr float kShapeOverlap = 0.03F;

    [[nodiscard]] bool hasBody() const noexcept;

    Simulation3D& simulation;
    JPH::Ref<JPH::Character> character;
};

} // namespace haylen::physics3d::jolt
