#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/ProcessMode.hpp"

namespace haylen::core {

// Frame-driven timers, which the built-in plugin `haylen.timers` owns. The time of every frame counts in `count`, also in a frame that an app that redraws on change skips, and the callbacks run inside `fire` on the frame thread. Each timer runs on scaled or unscaled time and has a process mode, so a timer of a pause menu keeps running while the game is paused. Starting a timer returns a connection that cancels it, and blocking the connection pauses the timer.
class TimerScheduler final {
  public:
    static constexpr std::string_view kService = "haylen.core.TimerScheduler";

    // A repeating timer runs at most this many times in one update and drops the intervals it still owes after that.
    static constexpr std::uint32_t kMaxCallsPerUpdate = 256;

    struct Options {
        // The mode `Inherit` follows the parent mode, and counts as `Pausable` without one.
        ProcessMode processMode = ProcessMode::Inherit;

        // Returns the mode of the parent that an inheriting timer follows, such as the scene that owns it. Every update asks again, so the timer follows the parent when its mode changes.
        std::function<ProcessMode()> parentMode{};

        // Counts real time, ignoring the time scale.
        bool unscaled = false;

        // Cancels the timer once the lifetime of the owner ended, before it would fire again.
        Lifetime owner{};
    };

    // Seconds of 0 or less fire on the next update, and seconds that are not finite throw `std::invalid_argument`.
    Connection after(float delaySeconds, std::function<void()> callback);
    Connection after(float delaySeconds, std::function<void()> callback, Options options);
    Connection every(float intervalSeconds, std::function<void()> callback, int count = -1);
    Connection every(float intervalSeconds, std::function<void()> callback, int count, Options options);

    void clear() noexcept;

    // Ends every timer and refuses new ones, as the app stops, so no timer outlives the code whose callbacks it holds.
    void close() noexcept;

    // Counts the time of the frame of the clock for every timer that its process mode lets run, and returns whether a timer is due, so an app that redraws on change updates the frame that fires it.
    bool count(const FrameClock& clock);

    // Fires the timers that are due, in the order they expired.
    void fire(const FrameClock& clock);

    [[nodiscard]] std::size_t size() const noexcept {
        return timers.size() + pending.size();
    }

  private:
    struct Timer final : Connection::Link {
        float interval = 0.0F;
        float remaining = 0.0F;
        int repeatsLeft = 0;
        Options options;
        bool paused = false;
        bool cancelled = false;
        bool firedThisUpdate = false;
        std::uint32_t callsThisUpdate = 0;
        std::function<void()> callback;

        void disconnect() override {
            cancelled = true;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return !isEnded();
        }

        // Whether the timer was cancelled, fired its last time or lost its owner.
        [[nodiscard]] bool isEnded() const noexcept {
            return cancelled || options.owner.isEnded();
        }
        void setBlocked(bool value) override {
            paused = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return paused;
        }
    };

    [[nodiscard]] static ProcessMode resolveMode(const Options& options);
    [[nodiscard]] static bool isRunning(const Timer& timer, const FrameClock& clock);
    [[nodiscard]] static float getStep(const Timer& timer, const FrameClock& clock) noexcept;

    Connection add(float interval, float delay, int count, std::function<void()> callback, Options options);
    void finishUpdate();

    std::vector<std::shared_ptr<Timer>> timers;
    std::vector<std::shared_ptr<Timer>> pending;

    // The due timers of the running update, as a heap of their remaining time and their place in the list, which every update reuses.
    std::vector<std::pair<float, std::size_t>> due;
    bool updating = false;
    bool closed = false;
};

} // namespace haylen::core
