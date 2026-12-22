#pragma once

#include <memory>
#include <string_view>

#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/tweens/TweenClient.hpp"
#include "haylen/tweens/TweenProvider.hpp"

namespace haylen::core {
class PropertyTween;
class Tween;
} // namespace haylen::core

namespace haylen::tweens {

// A tween of the engine lent as an object of the contract, which `play` of `haylen.tweens.Tweens` takes and releases once the tween ended, so a service of a plugin plays the tweens of scripts, while the service of the engine takes the tween behind it back as it is.
class TweenObject final : public TweenProvider {
  public:
    // Lends the tween and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static TweenClient lend(std::shared_ptr<core::Tween> tween);

    // Lends a tween of properties, which the service also makes the only tween that animates its fields with `overwrite`.
    [[nodiscard]] static TweenClient lend(std::shared_ptr<core::PropertyTween> tween);

    // Returns the lent tween of the engine behind an object of the contract, or null for a tween of another implementation.
    [[nodiscard]] static TweenObject* find(const TweenClient& tween) noexcept;

    [[nodiscard]] const std::shared_ptr<core::Tween>& getTween() const noexcept {
        return tween;
    }

    // Returns the tween of properties that was lent, or null for another kind of tween, such as a timeline.
    [[nodiscard]] const std::shared_ptr<core::PropertyTween>& getPropertyTween() const noexcept {
        return property;
    }

    [[nodiscard]] std::string_view getTag() noexcept override;
    [[nodiscard]] core::ProcessMode getProcessMode() noexcept override;
    [[nodiscard]] TweenClient::TimeSource getTimeSource() noexcept override;
    [[nodiscard]] core::MotionReduction getMotionReduction() noexcept override;
    [[nodiscard]] bool isPlaying() noexcept override;
    [[nodiscard]] bool isAlive() noexcept override;
    [[nodiscard]] bool isOwnerEnded() noexcept override;
    void advance(float seconds) override;
    void complete(bool withCallbacks) override;
    void cancel() override;
    void pause() noexcept override;
    void resume() noexcept override;
    void release() noexcept override;

  private:
    TweenObject(std::shared_ptr<core::Tween> lent, std::shared_ptr<core::PropertyTween> lentProperty) noexcept;

    std::shared_ptr<core::Tween> tween;
    std::shared_ptr<core::PropertyTween> property;
};

} // namespace haylen::tweens
