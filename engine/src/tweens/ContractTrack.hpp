#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TweenTrack.hpp"
#include "haylen/tweens/TweenTrackClient.hpp"

namespace haylen::tweens {

// The values that a track of `haylen.tweens.Tweens.animateTrack` writes, which the plugin that made it writes on its target and releases with the tween. The track names no field, so a newer tween takes over none of its values.
class ContractTrack final : public core::TweenTrack {
  public:
    // Takes the track at once, so it releases it whatever refuses the tween afterwards.
    explicit ContractTrack(TweenTrackClient made) noexcept : track(made) {}
    ~ContractTrack() override;

    ContractTrack(const ContractTrack&) = delete;
    ContractTrack& operator=(const ContractTrack&) = delete;

    void begin() override;
    void render(float progress, int loops) override;
    [[nodiscard]] bool isAlive() const override;
    [[nodiscard]] float getDistance() const override;
    [[nodiscard]] const core::Lifetime& getTarget() const noexcept override {
        return target;
    }
    void setTarget(core::Lifetime value) noexcept {
        target = std::move(value);
    }
    [[nodiscard]] std::vector<std::string> getFields() const override;
    bool release(std::string_view field) override;

  private:
    TweenTrackClient track;
    core::Lifetime target;
};

} // namespace haylen::tweens
