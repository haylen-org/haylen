#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/3d/physics/RigidCharacterMotion3D.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3DClient.hpp"

namespace haylen::physics3d {

class ContractSimulation3D;

// The motion of a rigid character that the simulation of a plugin makes through `haylen.physics3d.RigidCharacterMotion3D`, which releases the motion as it ends, while the simulation keeps the shape of its body.
class ContractRigidCharacterMotion3D final : public RigidCharacterMotion3D {
  public:
    ContractRigidCharacterMotion3D(RigidCharacterMotion3DClient motion, ContractSimulation3D& owner, const std::shared_ptr<const CollisionShape3D>& shape);
    ~ContractRigidCharacterMotion3D() override;

    ContractRigidCharacterMotion3D(const ContractRigidCharacterMotion3D&) = delete;
    ContractRigidCharacterMotion3D& operator=(const ContractRigidCharacterMotion3D&) = delete;

    void findGround() override;
    [[nodiscard]] math::Vec3 getVelocity() const override;
    void setVelocity(math::Vec3 value) override;
    [[nodiscard]] Body3D::Transform getTransform() const override;
    void setTransform(const Body3D::Transform& value) override;
    [[nodiscard]] CharacterGround3D::Found getGround() const override;
    [[nodiscard]] bool setShape(const std::shared_ptr<const CollisionShape3D>& value, CharacterFit3D fit) override;
    void configure(const RigidCharacter3D::Options& value) override;
    [[nodiscard]] std::optional<std::uint64_t> getBodyId() const override;

  private:
    RigidCharacterMotion3DClient client;
    ContractSimulation3D& simulation;
    std::optional<std::uint64_t> body;
};

} // namespace haylen::physics3d
