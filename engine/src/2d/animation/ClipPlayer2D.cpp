#include "haylen/2d/animation/ClipPlayer2D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/2d/animation/Pose2D.hpp"

namespace haylen::animation2d {

ClipPlayer2D::ClipPlayer2D(std::shared_ptr<const Skeleton2D> playedSkeleton, std::string_view name, const Options& options) : skeleton(std::move(playedSkeleton)), paused(options.paused) {
    if (!skeleton) {
        throw std::invalid_argument("A clip player needs the skeleton whose clip it plays.");
    }

    playhead.setLoop(options.loop);
    setSpeed(options.speed);
    setClip(name);
    if (options.time) {
        setTime(*options.time);
    }
}

void ClipPlayer2D::setClip(std::string_view name) {
    const Clip2D* found = skeleton->findClip(name);
    if (found == nullptr) {
        throw std::invalid_argument("The skeleton has no clip \"" + std::string(name) + "\".");
    }

    if (found == clip) {
        return;
    }

    clip = found;
    playhead.start(clip->duration);
}

void ClipPlayer2D::setTime(float value) {
    if (!std::isfinite(value) || value < 0.0F || value > clip->duration) {
        throw std::invalid_argument(std::format("The time {} lies outside the clip \"{}\", which lasts {} seconds.", value, clip->name, clip->duration));
    }

    playhead.setTime(value);
}

void ClipPlayer2D::setSpeed(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument(std::format("The speed of a clip player is a finite number, while it was given {}.", value));
    }

    playhead.setSpeed(value);
}

bool ClipPlayer2D::advance(float deltaSeconds) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument(std::format("A clip player updates by a finite time step of zero or more seconds, while it was given {}.", deltaSeconds));
    }

    if (paused) {
        playhead.hold();
        return false;
    }

    return playhead.move(deltaSeconds * playhead.getSpeed(), clip->events);
}

float ClipPlayer2D::getShare() const noexcept {
    return clip->duration > 0.0F ? playhead.getTime() / clip->duration : 0.0F;
}

bool ClipPlayer2D::advanceToShare(float share) {
    if (!(share >= 0.0F && share <= 1.0F)) {
        throw std::invalid_argument(std::format("A clip player follows a share of a pass from 0 to 1, while it was given {}.", share));
    }

    if (paused) {
        playhead.hold();
        return false;
    }

    return playhead.follow(share, clip->events);
}

void ClipPlayer2D::update(float deltaSeconds) {
    if (emitting) {
        throw std::logic_error("A clip player cannot update from a listener of its own events.");
    }

    report(advance(deltaSeconds));
}

void ClipPlayer2D::follow(float share) {
    if (emitting) {
        throw std::logic_error("A clip player cannot follow another clip from a listener of its own events.");
    }

    report(advanceToShare(share));
}

void ClipPlayer2D::report(bool completes) {
    if (getPassed().empty() && !completes) {
        return;
    }

    // A listener may set another clip or time, so the events and the end stay those of the clip that played them, read before the first listener runs.
    const Clip2D* played = clip;
    const float end = playhead.getTime();
    reporting.assign(getPassed().begin(), getPassed().end());
    emitting = true;
    try {
        for (const std::size_t event : reporting) {
            eventFired.emit(played->events[event]);
        }

        if (completes) {
            completed.emit({.time = end, .name = played->name});
        }
    } catch (...) {
        emitting = false;
        throw;
    }

    emitting = false;
}

void ClipPlayer2D::sample(Pose2D& pose, float weight, const BoneMask2D& mask) const {
    clip->sample(pose, playhead.getTime(), weight, mask);
}

void ClipPlayer2D::sampleAdditive(Pose2D& pose, float weight, const BoneMask2D& mask) const {
    clip->sampleAdditive(pose, playhead.getTime(), weight, mask);
}

} // namespace haylen::animation2d
