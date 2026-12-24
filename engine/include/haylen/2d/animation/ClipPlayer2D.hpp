#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/BoneMask2D.hpp"
#include "haylen/2d/animation/Clip2D.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/animation/Playhead.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Signal.hpp"

namespace haylen::animation2d {

class Pose2D;

// Plays one clip of a skeleton over time: it moves its time by the seconds of each update times its speed, which may be negative to play backward, wraps or turns at the ends as its loop mode says, samples the clip into a pose and reports the events it passes, in the order it passes them.
class ClipPlayer2D final {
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

    // Throws `std::invalid_argument` for no skeleton, a clip the skeleton lacks, a speed that is not finite and a time outside the clip.
    ClipPlayer2D(std::shared_ptr<const Skeleton2D> playedSkeleton, std::string_view clip, const Options& options);

    [[nodiscard]] const Clip2D& getClip() const noexcept {
        return *clip;
    }
    [[nodiscard]] const std::shared_ptr<const Skeleton2D>& getSkeleton() const noexcept {
        return skeleton;
    }

    // Plays another clip of the skeleton from its start, or from its end while the speed is negative. The clip that the player has already goes on as it plays, and `setTime` starts it over. Throws `std::invalid_argument` for a clip the skeleton lacks.
    void setClip(std::string_view name);

    // The time in the clip, from zero to its duration.
    [[nodiscard]] float getTime() const noexcept {
        return playhead.getTime();
    }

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

    [[nodiscard]] State save() const noexcept {
        return {.playhead = playhead.save(), .paused = paused};
    }

    // Takes back a state that a player of the same clip saved, without the events between.
    void restore(const State& state) noexcept {
        playhead.restore(state.playhead);
        paused = state.paused;
    }

    // Whether an update moves its time: it is not paused, not at the end of a clip that plays once, and its speed is not zero.
    [[nodiscard]] bool isMoving() const noexcept {
        return !paused && !playhead.isFinished() && playhead.getSpeed() != 0.0F;
    }

    // The share of one pass of the clip that its time reached, from 0 to 1, or 0 for a clip without length, which a clip that keeps step with this one follows.
    [[nodiscard]] float getShare() const noexcept;

    // Moves the time as `update` does without reporting anything, and returns whether a clip that plays once reached its end, while `getPassed` lists the events of the clip it passed until the next move. Throws `std::invalid_argument` for a time step that is not finite or below zero.
    [[nodiscard]] bool advance(float deltaSeconds);

    // Moves the time to a share of one pass of the clip as `animation::Playhead::follow` does unless paused, without reporting anything, as `advance` does. Throws `std::invalid_argument` for a share outside 0 to 1.
    [[nodiscard]] bool advanceToShare(float share);
    [[nodiscard]] std::span<const std::size_t> getPassed() const noexcept {
        return playhead.getPassed();
    }

    // Advances, then reports the events passed and the end of a clip that plays once. Throws `std::logic_error` when a listener of the player updates it.
    void update(float deltaSeconds);

    // Moves the time to a share of one pass of the clip as `advanceToShare` does, then reports what it passed as `update` does, so the clip keeps step with another clip. Throws `std::logic_error` when a listener of the player moves it.
    void follow(float share);

    // Samples the clip at the time of the player into a pose, mixed over it by the share `weight` and the shares of the mask, with the errors of `Clip2D::sample`.
    void sample(Pose2D& pose, float weight, const BoneMask2D& mask = {}) const;

    // Adds the clip at the time of the player over a pose as `Clip2D::sampleAdditive` does, with its errors.
    void sampleAdditive(Pose2D& pose, float weight, const BoneMask2D& mask = {}) const;

    // Reports each event the player passes.
    core::Signal<const animation::Event&> eventFired;

    // Reports that a player of `animation::Loop::Once` reached the end it plays toward, with the name of its clip and the time it ended at.
    core::Signal<const animation::Event&> completed;

  private:
    // Reports the events of the last move, and the end of a clip that plays once when the move completed it.
    void report(bool completes);

    std::shared_ptr<const Skeleton2D> skeleton;
    const Clip2D* clip = nullptr;
    animation::Playhead playhead;
    bool paused = false;
    bool emitting = false;

    // The events an update reports, which the next update reuses.
    std::vector<std::size_t> reporting;
};

} // namespace haylen::animation2d
