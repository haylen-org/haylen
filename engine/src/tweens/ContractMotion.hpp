#pragma once

#include "haylen/core/TweenMotion.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/tweens/MotionClient.hpp"

namespace haylen::tweens {

// The shape of one value of a tween that a motion of `haylen.tweens.Motions` made, which calls the motion of the plugin and releases it with the tween.
class ContractMotion final : public core::TweenMotion::Shape {
  public:
    explicit ContractMotion(MotionClient made) noexcept : motion(made) {}
    ~ContractMotion() override;

    ContractMotion(const ContractMotion&) = delete;
    ContractMotion& operator=(const ContractMotion&) = delete;

    [[nodiscard]] core::Variant evaluate(const core::Variant& from, const core::Variant& to, float progress) const override;
    [[nodiscard]] float getDistance(const core::Variant& from, const core::Variant& to) const override;

  private:
    MotionClient motion;
};

} // namespace haylen::tweens
