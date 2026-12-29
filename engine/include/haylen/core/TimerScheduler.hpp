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
    struct Timer;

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

        // How many times a timer of `every` fires, or a negative count to repeat until it is cancelled. A timer of `after` fires once.
        int count = -1;

        // Cancels the timer once the lifetime of the owner ended, before it would fire again.
        Lifetime owner{};
    };

    // The timers of a scheduler at one moment, which `save` fills and `restore` takes back. It holds the timers that ended since then too, so a restore brings them back with their callbacks.
    struct State {
        struct Entry {
            std::shared_ptr<Timer> timer;
            double interval = 0.0;
            double remaining = 0.0;
            int repeatsLeft = 0;
            bool paused = false;
        };

        std::vector<Entry> timers;
    };

    // Seconds of 0 or less fire on the next update, and seconds that are not finite throw `std::invalid_argument`.
    Connection after(double delaySeconds, std::function<void()> callback);
    Connection after(double delaySeconds, std::function<void()> callback, Options options);
    Connection every(double intervalSeconds, std::function<void()> callback);
    Connection every(double intervalSeconds, std::function<void()> callback, Options options);

    void clear() noexcept;

    // Ends every timer and refuses new ones, as the app stops, so no timer outlives the code whose callbacks it holds.
    void close() noexcept;

    // Counts the time of the frame of the clock for every timer that its process mode lets run, and returns whether a timer is due, so an app that redraws on change updates the frame that fires it.
    bool count(const FrameClock& clock);

    // Fires the timers that are due, in the order they expired.
    void fire(const FrameClock& clock);

    // Counts the seconds of one step of a simulation that runs its own steps, such as a match, and fires the timers that are due, so a scheduler of the simulation runs by its steps rather than by the frames. Its timers count the seconds whatever their time scale and as a game that is not paused. Throws `std::invalid_argument` for seconds that are negative or not finite, and `std::logic_error` from the callback of a timer, since an update of the scheduler runs then.
    void advance(double seconds);

    // Keeps the timers that run now in the state, which `restore` takes back, so the snapshots of a simulation hold its timers through a `core::StatePart`. The timers that ended or that lost their owner stay out of it. Both throw `std::logic_error` from the callback of a timer, since an update of the scheduler runs then.
    void save(State& state) const;
    void restore(const State& state);

    // The hash of the timers that run now, their times, counts and pauses in the order they were created, which is the same on every platform.
    [[nodiscard]] std::uint64_t computeStateHash() const;

    // Counts the timers that have not ended.
    [[nodiscard]] std::size_t size() const noexcept;

  private:
    struct Timer final : Connection::Link {
        // The seconds of 32 bits lose the time of a frame once a wait lasts hours, so the times keep 64.
        double interval = 0.0;
        double remaining = 0.0;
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
    [[nodiscard]] static double getStep(const Timer& timer, const FrameClock& clock) noexcept;

    Connection add(double interval, double delay, int count, std::function<void()> callback, Options options);
    void finishUpdate();
    void requireIdle() const;

    std::vector<std::shared_ptr<Timer>> timers;
    std::vector<std::shared_ptr<Timer>> pending;

    // The due timers of the running update, as a heap of their remaining time and their place in the list, which every update reuses.
    std::vector<std::pair<double, std::size_t>> due;
    bool updating = false;
    bool closed = false;
};

} // namespace haylen::core
