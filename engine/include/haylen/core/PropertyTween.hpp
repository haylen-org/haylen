#pragma once

#include <memory>
#include <utility>
#include <vector>

#include "haylen/core/Tween.hpp"
#include "haylen/core/TweenTrack.hpp"
#include "haylen/math/EasingCurve.hpp"

namespace haylen::core {

// A tween that animates values through its tracks with an easing curve. Without tracks it only takes time, which is how timelines hold intervals.
class PropertyTween final : public Tween {
  public:
    struct Options {
        // Whether the length is a speed in units per second instead of a time in seconds.
        bool speedBased = false;
    };

    // A speed-based tween reads the length as units per second and finds its duration from the distance its values travel when it starts.
    explicit PropertyTween(float length);
    PropertyTween(float length, const Options& options);

    void addTrack(std::unique_ptr<TweenTrack> track);

    void setEase(math::EasingCurve value) {
        ease = std::move(value);
    }
    [[nodiscard]] const math::EasingCurve& getEase() const noexcept {
        return ease;
    }

    [[nodiscard]] bool isSpeedBased() const noexcept {
        return speedBased;
    }

    // Resolves every track and shows the start values right away, which `from` tweens do so the target does not show its end values while the delay runs.
    void renderStart();

    [[nodiscard]] float getDuration() const noexcept override {
        return duration;
    }

  protected:
    void prepare() override;
    void renderLoop(float loopTime, float previous, int loops, bool silent) override;
    [[nodiscard]] float getRenderedProgress() const noexcept override {
        return easedProgress;
    }
    bool cancelTarget(const Lifetime& target) override;
    void yieldTo(const PropertyTween& newer) override;
    void discard() noexcept override;
    void releasePlayback() noexcept override;

  private:
    // Marks a walk over the tracks, whose values and curves may run code that ends the tween, so the tracks stay until the walk returns and leave with it when the tween ended meanwhile.
    class Walk final {
      public:
        explicit Walk(PropertyTween& value) noexcept : tween(value) {
            ++tween.walks;
        }
        ~Walk();

        Walk(const Walk&) = delete;
        Walk& operator=(const Walk&) = delete;

      private:
        PropertyTween& tween;
    };

    [[nodiscard]] bool areTargetsAlive() const;

    std::vector<std::unique_ptr<TweenTrack>> tracks;
    math::EasingCurve ease;
    float duration;
    float speed = 0.0F;
    float easedProgress = 0.0F;
    int walks = 0;
    bool speedBased;
    bool begun = false;
};

} // namespace haylen::core
