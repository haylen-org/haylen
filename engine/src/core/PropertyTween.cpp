#include "haylen/core/PropertyTween.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

namespace haylen::core {

PropertyTween::PropertyTween(float length) : PropertyTween(length, Options{}) {}

PropertyTween::PropertyTween(float length, const Options& options) : duration(options.speedBased ? 0.0F : length), speed(options.speedBased ? length : 0.0F), speedBased(options.speedBased) {
    if (!(length > 0.0F)) {
        throw std::invalid_argument(options.speedBased ? "A speed-based tween needs a positive speed." : "A tween needs a positive duration.");
    }
}

PropertyTween::Walk::~Walk() {
    --tween.walks;
    if (!tween.isActive()) {
        tween.releasePlayback();
    }
}

void PropertyTween::addTrack(std::unique_ptr<TweenTrack> track) {
    if (!track) {
        throw std::invalid_argument("A tween track cannot be empty.");
    }

    if (hasRendered()) {
        throw std::logic_error("Tracks can only be added before the tween starts.");
    }

    tracks.push_back(std::move(track));
}

bool PropertyTween::areTargetsAlive() const {
    return std::all_of(tracks.begin(), tracks.end(), [](const std::unique_ptr<TweenTrack>& track) { return track->isAlive(); });
}

void PropertyTween::prepare() {
    if (begun) {
        return;
    }

    if (!areTargetsAlive()) {
        cancel();
        return;
    }

    begun = true;
    const Walk walk(*this);

    for (const std::unique_ptr<TweenTrack>& track : tracks) {
        track->begin();
    }

    // A speed-based tween travels its longest value at the speed, and one that goes nowhere ends at once.
    if (speedBased) {
        float distance = 0.0F;
        for (const std::unique_ptr<TweenTrack>& track : tracks) {
            distance = std::max(distance, track->getDistance());
        }

        duration = std::max(distance / speed, 1e-4F);
    }
}

void PropertyTween::renderStart() {
    prepare();

    if (isActive()) {
        renderLoop(0.0F, -1.0F, 0, true);
    }
}

void PropertyTween::renderLoop(float loopTime, float, int loops, bool) {
    if (!areTargetsAlive()) {
        cancel();
        return;
    }

    const Walk walk(*this);
    easedProgress = ease.apply(duration > 0.0F ? loopTime / duration : 1.0F);

    if (!isActive()) {
        return;
    }

    if (!std::isfinite(easedProgress)) {
        throw std::runtime_error("The easing of a tween returned a value that is not a finite number.");
    }

    for (const std::unique_ptr<TweenTrack>& track : tracks) {
        track->render(easedProgress, loops);
    }
}

bool PropertyTween::cancelTarget(const Lifetime& target) {
    const bool animates = std::any_of(tracks.begin(), tracks.end(), [&target](const std::unique_ptr<TweenTrack>& track) { return track->getTarget() == target; });
    if (animates) {
        cancel();
    }

    return animates;
}

void PropertyTween::yieldTo(const PropertyTween& newer) {
    if (&newer == this) {
        return;
    }

    for (const std::unique_ptr<TweenTrack>& incoming : newer.tracks) {
        for (const std::string& field : incoming->getFields()) {
            for (const std::unique_ptr<TweenTrack>& track : tracks) {
                if (track->getTarget() == incoming->getTarget()) {
                    static_cast<void>(track->release(field));
                }
            }
        }
    }

    // A tween that animated values and has none left has nothing to do anymore.
    const bool empty = std::all_of(tracks.begin(), tracks.end(), [](const std::unique_ptr<TweenTrack>& track) { return track->getFields().empty(); });
    if (!tracks.empty() && empty) {
        cancel();
    }
}

void PropertyTween::discard() noexcept {
    Tween::discard();
    releasePlayback();
}

// The tracks hold their targets and the motions of plugins, and a curve of a function holds what it captured, such as a Lua function that refers to the tween. A motion that is released may reach the tween again, which then finds it without tracks.
void PropertyTween::releasePlayback() noexcept {
    if (walks > 0) {
        return;
    }

    const std::vector<std::unique_ptr<TweenTrack>> ended = std::exchange(tracks, {});
    if (ease.getKind() == math::EasingCurve::Kind::Custom) {
        ease = {};
    }
}

} // namespace haylen::core
