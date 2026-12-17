#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/FrameClock.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {

// Plays tweens on a clock that accepts long frames, so a test can jump through time in one step.
class TweenRig final {
  public:
    // A target of the tweens, with a number and a vector to animate, whose lifetime ends with it.
    struct Box {
        double x = 0.0;
        math::Vec2 position{};
        LifetimeSource lifetime{};
    };

    // Advances the clock by a frame and runs its fixed steps as the engine does, then updates the tweens.
    void step(double seconds) {
        clock.advance(seconds);
        while (clock.consumeFixedStep()) {}

        tweens.update(clock);
    }

    // Returns a tween of the `x` of the box, added to the manager unless told otherwise.
    std::shared_ptr<PropertyTween> tweenX(Box& box, float duration, TweenProperty property, bool add = true) {
        auto tween = std::make_shared<PropertyTween>(duration);
        tween->addTrack(numberTrack(box, std::move(property)));

        if (add) {
            tweens.add(tween);
        }

        return tween;
    }

    static std::unique_ptr<PropertyTrack> numberTrack(Box& box, TweenProperty property) {
        // clang-format off
        return std::make_unique<PropertyTrack>(box.lifetime.getLifetime(), std::vector<std::string>{"x"}, [&box] { return Variant::fromNumber(box.x); }, [&box](const Variant& value) {
            box.x = value.getNumber();
            return true;
        }, std::move(property));
        // clang-format on
    }

    // The longest frame of a test and the fixed steps it holds, so no frame drops time.
    static constexpr double kLongestFrame = 100.0;
    static constexpr double kFixedStep = 1.0 / 60.0;

    FrameClock clock{kFixedStep, kLongestFrame, static_cast<std::uint32_t>(kLongestFrame / kFixedStep) + 1};
    TweenManager tweens;
};

} // namespace haylen::core
