#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/animation/Playhead.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Signal.hpp"

namespace haylen::animation3d {

// Plays one clip over time: it moves its time by the seconds of each update times its speed, which may be negative to play backward, wraps or turns at the ends as its loop mode says, samples every track of the clip into its values and reports the events it passes, in the order it passes them, on the thread that updates it.
class ClipPlayer3D final {
  public:
    struct Options {
        animation::Loop loop = animation::Loop::Loop;
        float speed = 1.0F;
        bool paused = false;

        // The time to start at, which is the start of the clip, or its end while the speed is negative, without one.
        std::optional<float> time{};
    };

    // The time of the player and whether it is paused, which `save` copies and `restore` takes back for the snapshots of a simulation.
    struct State {
        animation::Playhead::State playhead{};
        bool paused = false;

        void mix(core::Fnv1a<std::uint64_t>& hash) const noexcept {
            playhead.mix(hash);
            hash.mix(paused ? 1U : 0U);
        }
    };

    // Throws `std::invalid_argument` for no clip, a speed that is not finite and a time outside the clip.
    explicit ClipPlayer3D(std::shared_ptr<const Clip3D> clip);
    ClipPlayer3D(std::shared_ptr<const Clip3D> clip, const Options& options);

    [[nodiscard]] const Clip3D& getClip() const noexcept {
        return *clip;
    }
    [[nodiscard]] const std::shared_ptr<const Clip3D>& getClipPointer() const noexcept {
        return clip;
    }

    // Plays another clip from its start, or from its end while the speed is negative. The clip that the player has already goes on as it plays, and `setTime` starts it over.
    void setClip(std::shared_ptr<const Clip3D> value);

    // The time in the clip, from zero to its duration.
    [[nodiscard]] float getTime() const noexcept;

    // The seconds of the clip that played since it started or since its time was set, from that time on, which keep growing past the ends of a clip that loops.
    [[nodiscard]] double getElapsed() const noexcept {
        return playhead.getElapsed();
    }

    // Moves to a time without passing the events between, and reports the events at that time once the next update moves on from it. Throws `std::invalid_argument` for a time outside the clip.
    void setTime(float value);

    [[nodiscard]] float getSpeed() const noexcept {
        return playhead.getSpeed();
    }

    // Throws `std::invalid_argument` for a speed that is not finite.
    void setSpeed(float value);
    [[nodiscard]] bool isPaused() const noexcept {
        return paused;
    }
    void setPaused(bool value) noexcept {
        paused = value;
    }
    [[nodiscard]] animation::Loop getLoop() const noexcept {
        return playhead.getLoop();
    }
    void setLoop(animation::Loop value) noexcept {
        playhead.setLoop(value);
    }

    // Whether a player of `animation::Loop::Once` reached the end it plays toward.
    [[nodiscard]] bool isFinished() const noexcept {
        return playhead.isFinished();
    }

    // Whether an update moves its time: it is not paused, not at the end of a clip that plays once, and its speed is not zero.
    [[nodiscard]] bool isMoving() const noexcept {
        return !paused && !playhead.isFinished() && playhead.getSpeed() != 0.0F;
    }

    // The values of every track as of the last update or time set, laid out as `Clip3D::sample` writes them.
    [[nodiscard]] std::span<const float> getValues() const noexcept {
        return values;
    }

    [[nodiscard]] State save() const noexcept {
        return {.playhead = playhead.save(), .paused = paused};
    }

    // Takes back a state that a player of the same clip saved and samples the clip at its time, without the events between.
    void restore(const State& state);

    // Moves the time by `deltaSeconds` times the speed unless paused, samples the clip and then reports the events passed and the end of a clip that plays once. Allocates nothing once the events of one update fit what earlier updates held. Throws `std::invalid_argument` for a time step that is not finite or below zero, and `std::logic_error` when a listener of the player updates it.
    void update(float deltaSeconds);

    // The count of times the last update or follow wrapped from the end of the clip to its start, negative while it played backward, as `animation::Playhead::getWraps` counts them.
    [[nodiscard]] double getWraps() const noexcept {
        return playhead.getWraps();
    }

    // The share of one pass of the clip that its time reached, from 0 to 1, or 0 for a clip without length, which a clip that keeps step with this one follows.
    [[nodiscard]] float getShare() const noexcept;

    // Moves the time to a share of one pass of the clip as `animation::Playhead::follow` does unless paused, samples the clip and reports what it passed as `update` does, so the clip keeps step with another clip. Throws `std::invalid_argument` for a share outside 0 to 1, and `std::logic_error` when a listener of the player moves it.
    void follow(float share);

    // Reports each event the player passes.
    core::Signal<const animation::Event&> eventFired;

    // Reports that a player of `animation::Loop::Once` reached the end it plays toward, with the name of its clip and the time it ended at.
    core::Signal<const animation::Event&> completed;

  private:
    // Samples the clip where the playhead stands, unless the values are those of that time already, as they are for a clip that rests.
    void resample();

    // Samples the clip and reports the events of the last move of the playhead, and the end of a clip that plays once when the move completed it.
    void report(bool completes);

    std::shared_ptr<const Clip3D> clip;
    animation::Playhead playhead;
    bool paused = false;
    bool emitting = false;

    // The events that the running report hands its listeners, which the next one reuses.
    std::vector<std::size_t> reporting;
    std::vector<float> values;
    std::vector<std::size_t> cursors;

    // The time that the values were sampled at.
    std::optional<float> sampled;
};

} // namespace haylen::animation3d
