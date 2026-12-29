#include "haylen/3d/animation/ClipPlayer3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::animation3d {

ClipPlayer3D::ClipPlayer3D(std::shared_ptr<const Clip3D> playedClip) : ClipPlayer3D(std::move(playedClip), Options{}) {}

ClipPlayer3D::ClipPlayer3D(std::shared_ptr<const Clip3D> playedClip, const Options& options) : paused(options.paused) {
    playhead.setLoop(options.loop);
    setSpeed(options.speed);
    setClip(std::move(playedClip));
    if (options.time) {
        setTime(*options.time);
    }
}

void ClipPlayer3D::setClip(std::shared_ptr<const Clip3D> value) {
    if (!value) {
        throw std::invalid_argument("A clip player needs a clip to play.");
    }

    if (value == clip) {
        return;
    }

    clip = std::move(value);
    values.assign(clip->getValueCount(), 0.0F);
    cursors.assign(clip->getTracks().size(), 0);
    sampled.reset();
    playhead.start(clip->getDuration());
    resample();
}

float ClipPlayer3D::getTime() const noexcept {
    return playhead.getTime();
}

void ClipPlayer3D::setTime(float value) {
    if (!std::isfinite(value) || value < 0.0F || value > clip->getDuration()) {
        throw std::invalid_argument(std::format("The time {} lies outside the clip \"{}\", which lasts {} seconds.", value, clip->getName(), clip->getDuration()));
    }

    playhead.setTime(value);
    resample();
}

void ClipPlayer3D::setSpeed(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument(std::format("The speed of a clip player is a finite number, while it was given {}.", value));
    }

    playhead.setSpeed(value);
}

void ClipPlayer3D::restore(const State& state) {
    playhead.restore(state.playhead);
    paused = state.paused;
    resample();
}

void ClipPlayer3D::update(float deltaSeconds) {
    if (emitting) {
        throw std::logic_error("A clip player cannot update from a listener of its own events.");
    }

    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument(std::format("A clip player updates by a finite time step of zero or more seconds, while it was given {}.", deltaSeconds));
    }

    if (paused) {
        playhead.hold();
        return;
    }

    report(playhead.move(deltaSeconds * playhead.getSpeed(), clip->getEvents()));
}

float ClipPlayer3D::getShare() const noexcept {
    return clip->getDuration() > 0.0F ? playhead.getTime() / clip->getDuration() : 0.0F;
}

void ClipPlayer3D::follow(float share) {
    if (emitting) {
        throw std::logic_error("A clip player cannot follow another clip from a listener of its own events.");
    }

    if (!(share >= 0.0F && share <= 1.0F)) {
        throw std::invalid_argument(std::format("A clip player follows a share of a pass from 0 to 1, while it was given {}.", share));
    }

    if (paused) {
        playhead.hold();
        return;
    }

    report(playhead.follow(share, clip->getEvents()));
}

void ClipPlayer3D::report(bool completes) {
    resample();
    if (playhead.getPassed().empty() && !completes) {
        return;
    }

    // A listener may set another clip, time or state, so the events and the end stay those of the clip that played them, read before the first listener runs.
    const std::shared_ptr<const Clip3D> played = clip;
    const float end = playhead.getTime();
    reporting.assign(playhead.getPassed().begin(), playhead.getPassed().end());
    emitting = true;
    try {
        for (const std::size_t event : reporting) {
            eventFired.emit(played->getEvents()[event]);
        }

        if (completes) {
            completed.emit({.time = end, .name = played->getName()});
        }
    } catch (...) {
        emitting = false;
        throw;
    }

    emitting = false;
}

void ClipPlayer3D::resample() {
    if (sampled == getTime()) {
        return;
    }

    clip->sample(getTime(), values, cursors);
    sampled = getTime();
}

} // namespace haylen::animation3d
