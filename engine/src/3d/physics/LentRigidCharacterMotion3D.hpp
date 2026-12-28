#pragma once

#include <memory>

#include "haylen/3d/physics/RigidCharacterMotion3D.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3DClient.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::physics3d {

// The motion of a rigid character of a backend of the engine lent through `haylen.physics3d.RigidCharacterMotion3D`, such as the motion of the built-in backend that a backend of a plugin wraps, which keeps the motion until the receiver releases it.
class LentRigidCharacterMotion3D final : public RigidCharacterMotion3DProvider {
  public:
    // Lends the motion and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static RigidCharacterMotion3DClient lend(std::unique_ptr<RigidCharacterMotion3D> motion);

    void findGround() noexcept override;
    [[nodiscard]] haylen::math::Vec3 getVelocity() noexcept override;
    void setVelocity(haylen::math::Vec3 value) noexcept override;
    [[nodiscard]] BodyTransform3D getTransform() noexcept override;
    void setTransform(const BodyTransform3D& value) override;
    [[nodiscard]] CharacterMotion3DClient::Ground getGround() noexcept override;
    [[nodiscard]] bool setShape(Shape3DClient shape, CharacterMotion3DClient::Fit fit) override;
    void configure(const RigidCharacterMotion3DClient::Options& options) override;
    [[nodiscard]] HaylenHandle getBodyId() noexcept override;
    void release() noexcept override;

  private:
    explicit LentRigidCharacterMotion3D(std::unique_ptr<RigidCharacterMotion3D> lent) noexcept;

    std::unique_ptr<RigidCharacterMotion3D> motion;
};

} // namespace haylen::physics3d
