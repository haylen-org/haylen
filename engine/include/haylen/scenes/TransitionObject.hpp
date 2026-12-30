#pragma once

#include <memory>

#include "haylen/math/EasingCurve.hpp"
#include "haylen/scenes/TransitionClient.hpp"
#include "haylen/scenes/TransitionProvider.hpp"

namespace haylen::core {
class Engine;
class TransitionEffect;
} // namespace haylen::core

namespace haylen::scenes {

// The effect of a transition of the engine with the easing curve of its progress, lent as an object of the contract, which a change of `haylen.scenes.Scenes` takes as its `custom` transition and which `makeEffect` and the factories of effects return, while the service of the engine takes the effect and the curve behind it back as they are and a service of a plugin plays it through its functions.
class TransitionObject final : public TransitionProvider {
  public:
    // Lends the effect with its curve, which draws in the frames of the engine, and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static TransitionClient lend(core::Engine& engine, std::shared_ptr<core::TransitionEffect> effect, math::EasingCurve curve);

    // Returns the effect behind a transition, the one that the engine lent or one that draws the transition of a plugin through its functions, and takes the transition over, which is released with the effect or at once. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a transition of a plugin whose needs no change can meet.
    [[nodiscard]] static std::shared_ptr<core::TransitionEffect> takeEffect(core::Engine& engine, TransitionClient transition);

    // Returns the lent transition of the engine behind an object of the contract, or null for a transition of another implementation.
    [[nodiscard]] static TransitionObject* find(const TransitionClient& transition) noexcept;

    [[nodiscard]] const std::shared_ptr<core::TransitionEffect>& getEffect() const noexcept {
        return effect;
    }

    [[nodiscard]] const math::EasingCurve& getCurve() const noexcept {
        return curve;
    }

    [[nodiscard]] TransitionClient::Needs getNeeds() override;
    [[nodiscard]] float ease(float progress) override;
    void render(const TransitionClient::Frames& frames) override;
    [[nodiscard]] TransitionClient::Placement getPlacement(TransitionClient::Image image, float progress) override;
    void release() noexcept override;

  private:
    TransitionObject(core::Engine& engineOfEffect, std::shared_ptr<core::TransitionEffect> lent, math::EasingCurve lentCurve) noexcept;

    core::Engine& engine;
    std::shared_ptr<core::TransitionEffect> effect;
    math::EasingCurve curve;
};

} // namespace haylen::scenes
