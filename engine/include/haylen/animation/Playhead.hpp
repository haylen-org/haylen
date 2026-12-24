#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/animation/Event.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/core/Fnv1a.hpp"

namespace haylen::animation {

// The time of a clip that plays, which the clip players of both dimensions share: it moves by an amount that is negative to play backward, wraps or turns at the ends as its loop mode says, and finds the events of the clip that it passes, in the order it passes them.
class Playhead final {
  public:
    // A move that passes the clip many times finds the events of the last passes it makes, at most this many.
    static constexpr int kMaxReportedPasses = 3;

    // Where a playhead stands and how it moves, which `save` copies and `restore` takes back, so the clip players of both dimensions keep their time in the snapshots of a simulation.
    struct State {
        float duration = 0.0F;
        Loop loop = Loop::Loop;
        float speed = 1.0F;
        bool finished = false;
        bool fresh = true;
        float phase = 0.0F;
        double elapsed = 0.0;

        // Mixes every value into a hash in a fixed order, the numbers by their bits.
        void mix(core::Fnv1a<std::uint64_t>& hash) const noexcept;
    };

    // The time that a clip of the duration starts at: its start, or its end while the speed is negative.
    [[nodiscard]] static float getStart(float clipDuration, float clipSpeed) noexcept {
        return clipSpeed < 0.0F ? clipDuration : 0.0F;
    }

    // Starts a clip of the duration from its start, or from its end while the speed is negative.
    void start(float clipDuration) noexcept;

    [[nodiscard]] float getDuration() const noexcept {
        return duration;
    }

    // The time in the clip, from zero to its duration.
    [[nodiscard]] float getTime() const noexcept;

    // Moves to a time of the clip without passing the events between, whose events the next move finds once it moves on from it.
    void setTime(float value) noexcept;

    // The seconds of the clip that the playhead moved through since it started or since its time was set, from that time on, which keep growing past the ends of the clip.
    [[nodiscard]] double getElapsed() const noexcept {
        return elapsed;
    }

    [[nodiscard]] float getSpeed() const noexcept {
        return speed;
    }

    // A finished playhead that turns around has its way ahead of it again, so it is no longer finished.
    void setSpeed(float value) noexcept;
    [[nodiscard]] Loop getLoop() const noexcept {
        return loop;
    }
    // Goes on from the time in the clip with another mode, forward along a clip that turns at the ends. The mode that the playhead has already changes nothing.
    void setLoop(Loop value) noexcept;

    // Whether a playhead of `Loop::Once` reached the end it plays toward, which a playhead that starts or whose time was set at that end reaches with its next move.
    [[nodiscard]] bool isFinished() const noexcept {
        return finished;
    }

    // Moves the time by `amount` and keeps the indices of the events it passes, which `getPassed` returns until the next move. Returns whether a playhead of `Loop::Once` reached its end with this move. Allocates nothing once the events of one move fit what earlier moves held.
    [[nodiscard]] bool move(float amount, std::span<const Event> events);

    // Moves the time to a share of one pass, from 0 to 1, by the shorter way, around an end for a playhead that loops and through a turn for one that turns at the ends, keeping the events it passes as `move` does, so a clip follows another clip at the same share of a pass. Returns what `move` returns.
    [[nodiscard]] bool follow(float share, std::span<const Event> events);

    // Stands still for an update, as a paused player does, so neither the events nor the wraps of the last move count again.
    void hold() noexcept {
        passed.clear();
        wraps = 0.0;
    }

    [[nodiscard]] State save() const noexcept;

    // Takes back a state that `save` copied, without passing the events between, so the next move finds the events as the saved playhead would.
    void restore(const State& state) noexcept;

    [[nodiscard]] std::span<const std::size_t> getPassed() const noexcept {
        return passed;
    }

    // The count of times the last move crossed the end of the cycle into its start, negative for a move backward, so a measure of how far a clip that loops carried something adds a whole pass for each one. A start, a time set and a restore make it zero.
    [[nodiscard]] double getWraps() const noexcept {
        return wraps;
    }

  private:
    // The length of one cycle of the phase: the duration, or twice it for a playhead that turns at the ends.
    [[nodiscard]] float getPeriod() const noexcept;
    [[nodiscard]] float timeOfPhase(float value) const noexcept;
    void moveForward(float amount, std::span<const Event> events);
    void moveBackward(float amount, std::span<const Event> events);

    // Collects the events of the phases from `from` to `to`, forward when `to` lies after `from` and backward otherwise, with the events at `from` when `withStart` is set.
    void collect(float from, float to, bool withStart, std::span<const Event> events);
    void collectAt(float at, std::size_t event, float from, float to, bool forward, bool withStart);

    float duration = 0.0F;
    Loop loop = Loop::Loop;
    float speed = 1.0F;
    bool finished = false;

    // Whether the events at the current time wait to be found, as after a start or a time set.
    bool fresh = true;

    // The place in one cycle: the time itself, or for a playhead that turns at the ends the time forward in the first half and back in the second.
    float phase = 0.0F;
    double elapsed = 0.0;
    double wraps = 0.0;
    std::vector<std::size_t> passed;
};

} // namespace haylen::animation
