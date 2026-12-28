#pragma once

#include <memory>

#include "haylen/3d/physics/CharacterMotion3D.hpp"
#include "haylen/3d/physics/CharacterMotion3DClient.hpp"
#include "haylen/3d/physics/CharacterMotion3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::physics3d {

// The motion of a character of a backend of the engine lent through `haylen.physics3d.CharacterMotion3D`, such as the motion of the built-in backend that a backend of a plugin wraps, which keeps the motion until the receiver releases it.
class LentCharacterMotion3D final : public CharacterMotion3DProvider {
  public:
    // Lends the motion and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static CharacterMotion3DClient lend(std::unique_ptr<CharacterMotion3D> motion);

    [[nodiscard]] haylen::math::Vec3 move(const CharacterMotion3DClient::Move& request) override;
    void refreshGround() noexcept override;
    [[nodiscard]] BodyTransform3D getTransform() noexcept override;
    void setTransform(const BodyTransform3D& value) override;
    [[nodiscard]] CharacterMotion3DClient::Ground getGround() noexcept override;
    [[nodiscard]] bool setShape(Shape3DClient shape, CharacterMotion3DClient::Fit fit) override;
    void configure(const CharacterMotion3DClient::Options& options) override;
    [[nodiscard]] HaylenHandle getBodyId() noexcept override;
    void release() noexcept override;

  private:
    explicit LentCharacterMotion3D(std::unique_ptr<CharacterMotion3D> lent) noexcept;

    std::unique_ptr<CharacterMotion3D> motion;
};

} // namespace haylen::physics3d
