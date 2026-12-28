#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/3d/physics/CharacterMotion3D.hpp"
#include "haylen/3d/physics/CharacterMotion3DClient.hpp"

namespace haylen::physics3d {

class ContractSimulation3D;

// The motion of a character that the simulation of a plugin makes through `haylen.physics3d.CharacterMotion3D`, which releases the motion as it ends. The character keeps the shapes that the motion borrows, and the simulation keeps the shape of the inner body while the motion has one.
class ContractCharacterMotion3D final : public CharacterMotion3D {
  public:
    ContractCharacterMotion3D(CharacterMotion3DClient motion, ContractSimulation3D& owner, const Character3D::Options& options);
    ~ContractCharacterMotion3D() override;

    ContractCharacterMotion3D(const ContractCharacterMotion3D&) = delete;
    ContractCharacterMotion3D& operator=(const ContractCharacterMotion3D&) = delete;

    [[nodiscard]] math::Vec3 move(math::Vec3 velocity, math::Vec3 gravity, float deltaSeconds) override;
    void refreshGround() override;
    [[nodiscard]] Body3D::Transform getTransform() const override;
    void setTransform(const Body3D::Transform& value) override;
    [[nodiscard]] CharacterGround3D::Found getGround() const override;
    [[nodiscard]] bool setShape(const std::shared_ptr<const CollisionShape3D>& value, CharacterFit3D fit) override;
    void configure(const Character3D::Options& value) override;
    [[nodiscard]] std::optional<std::uint64_t> getBodyId() const override;

  private:
    // Tells the simulation the inner body that the motion has now and its shape, which is the shape of the character without an inner shape of its own.
    void trackBody();

    CharacterMotion3DClient client;
    ContractSimulation3D& simulation;
    std::shared_ptr<const CollisionShape3D> shape;
    std::shared_ptr<const CollisionShape3D> innerShape;
    std::optional<std::uint64_t> body;
};

} // namespace haylen::physics3d
