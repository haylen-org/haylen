#include "haylen/core/TimerScheduler.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::core {

Connection TimerScheduler::after(float delaySeconds, std::function<void()> callback) {
    return after(delaySeconds, std::move(callback), Options{});
}

Connection TimerScheduler::after(float delaySeconds, std::function<void()> callback, Options options) {
    return add(0.0F, delaySeconds, 1, std::move(callback), options);
}

Connection TimerScheduler::every(float intervalSeconds, std::function<void()> callback, int count) {
    return every(intervalSeconds, std::move(callback), count, Options{});
}

Connection TimerScheduler::every(float intervalSeconds, std::function<void()> callback, int count, Options options) {
    if (count == 0) {
        throw std::invalid_argument("A repeating timer needs a positive count, or a negative count to repeat until it is cancelled.");
    }

    return add(intervalSeconds, intervalSeconds, count, std::move(callback), options);
}

ProcessMode TimerScheduler::resolveMode(const Options& options) {
    return options.processMode == ProcessMode::Inherit && options.parentMode ? options.parentMode() : options.processMode;
}

Connection TimerScheduler::add(float interval, float delay, int count, std::function<void()> callback, Options options) {
    if (closed) {
        throw std::logic_error("The app stopped, so it starts no more timers.");
    }

    if (!callback) {
        throw std::invalid_argument("A timer needs a callback.");
    }

    if (!std::isfinite(interval) || !std::isfinite(delay)) {
        throw std::invalid_argument("A timer needs a finite number of seconds.");
    }

    auto timer = std::make_shared<Timer>();
    timer->interval = std::max(0.0F, interval);
    timer->remaining = std::max(0.0F, delay);
    timer->repeatsLeft = count;
    timer->options = std::move(options);
    timer->callback = std::move(callback);

    // Timers created from a callback start on the next update so the running iteration stays valid.
    std::vector<std::shared_ptr<Timer>>& destination = updating ? pending : timers;
    destination.push_back(timer);
    return Connection(std::weak_ptr<Connection::Link>(timer));
}

void TimerScheduler::close() noexcept {
    clear();
    closed = true;
}

void TimerScheduler::clear() noexcept {
    for (const std::shared_ptr<Timer>& timer : pending) {
        timer->cancelled = true;
    }

    pending.clear();

    for (const std::shared_ptr<Timer>& timer : timers) {
        timer->cancelled = true;
    }

    // During an update the running iteration still walks the list, so timers are only marked and removed when it ends.
    if (!updating) {
        timers.clear();
    }
}

bool TimerScheduler::count(const FrameClock& clock) {
    bool firing = false;
    for (const std::shared_ptr<Timer>& timer : timers) {
        if (!isRunning(*timer, clock)) {
            continue;
        }

        timer->remaining -= getStep(*timer, clock);
        firing = firing || (timer->remaining <= 0.0F && timer->repeatsLeft != 0);
    }

    return firing;
}

void TimerScheduler::fire(const FrameClock& clock) {
    updating = true;
    due.clear();

    // A timer that its process mode holds keeps its remaining time and cannot fire in this update.
    for (std::size_t index = 0; index < timers.size(); ++index) {
        Timer& timer = *timers[index];
        const bool running = isRunning(timer, clock);
        timer.firedThisUpdate = !running;
        timer.callsThisUpdate = 0;
        if (running && timer.remaining <= 0.0F && timer.repeatsLeft != 0) {
            due.emplace_back(timer.remaining, index);
        }
    }

    // Due timers fire in the order they expired, the earlier one in the list first on a tie, so a timer can still cancel another one that expires later in the same update. A repeating timer that fell behind fires again while it is still due, and the timers that the callbacks create wait in the pending list for the next update.
    std::ranges::make_heap(due, std::greater<>());

    try {
        while (!due.empty()) {
            std::ranges::pop_heap(due, std::greater<>());
            const std::size_t index = due.back().second;
            due.pop_back();
            Timer& timer = *timers[index];
            if (timer.isEnded() || timer.paused || timer.firedThisUpdate || timer.repeatsLeft == 0) {
                continue;
            }

            if (timer.repeatsLeft > 0) {
                --timer.repeatsLeft;
            }

            timer.remaining += timer.interval;

            // A timer that owes more calls than one update runs, as one with a tiny interval does, drops the rest of its debt.
            if (++timer.callsThisUpdate >= kMaxCallsPerUpdate && timer.remaining <= 0.0F) {
                timer.remaining = timer.interval;
            }

            timer.firedThisUpdate = timer.interval <= 0.0F;
            timer.cancelled = timer.repeatsLeft == 0;
            timer.callback();

            if (!timer.isEnded() && !timer.paused && !timer.firedThisUpdate && timer.remaining <= 0.0F) {
                due.emplace_back(timer.remaining, index);
                std::ranges::push_heap(due, std::greater<>());
            }
        }
    } catch (...) {
        finishUpdate();
        throw;
    }

    finishUpdate();
}

void TimerScheduler::advance(float seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0F) {
        throw std::invalid_argument("A timer scheduler advances by a finite number of seconds of 0 or more.");
    }

    requireIdle();

    // A clock whose one fixed step is the step of the simulation hands every timer the whole step.
    FrameClock step(seconds, seconds, 1);
    step.advance(seconds);
    count(step);
    fire(step);
}

void TimerScheduler::requireIdle() const {
    if (updating) {
        throw std::logic_error("A timer scheduler advances, saves and restores its timers between its updates, never from the callback of a timer.");
    }
}

void TimerScheduler::save(State& state) const {
    requireIdle();
    state.timers.clear();
    for (const std::shared_ptr<Timer>& timer : timers) {
        if (!timer->isEnded()) {
            state.timers.push_back({.timer = timer, .interval = timer->interval, .remaining = timer->remaining, .repeatsLeft = timer->repeatsLeft, .paused = timer->paused});
        }
    }
}

// The timers that started after the state end, and the ones of the state run again as they were, also the ones that fired their last time or were cancelled since then.
void TimerScheduler::restore(const State& state) {
    requireIdle();
    for (const std::shared_ptr<Timer>& timer : timers) {
        timer->cancelled = true;
    }

    timers.clear();
    for (const State::Entry& entry : state.timers) {
        Timer& timer = *entry.timer;
        timer.interval = entry.interval;
        timer.remaining = entry.remaining;
        timer.repeatsLeft = entry.repeatsLeft;
        timer.paused = entry.paused;
        timer.cancelled = false;
        timers.push_back(entry.timer);
    }
}

std::size_t TimerScheduler::size() const noexcept {
    const auto runs = [](const std::shared_ptr<Timer>& timer) { return !timer->isEnded(); };
    return static_cast<std::size_t>(std::ranges::count_if(timers, runs) + std::ranges::count_if(pending, runs));
}

std::uint64_t TimerScheduler::computeStateHash() const {
    Fnv1a<std::uint64_t> hash;
    for (const std::shared_ptr<Timer>& timer : timers) {
        if (timer->isEnded()) {
            continue;
        }

        hash.mix(std::bit_cast<std::uint32_t>(timer->interval));
        hash.mix(std::bit_cast<std::uint32_t>(timer->remaining));
        hash.mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(timer->repeatsLeft)));
        hash.mix(timer->paused ? 1U : 0U);
    }

    return hash.getValue();
}

bool TimerScheduler::isRunning(const Timer& timer, const FrameClock& clock) {
    return !timer.isEnded() && !timer.paused && clock.canProcess(resolveMode(timer.options));
}

float TimerScheduler::getStep(const Timer& timer, const FrameClock& clock) noexcept {
    return static_cast<float>(timer.options.unscaled ? clock.getUnscaledDelta() : clock.getDelta());
}

void TimerScheduler::finishUpdate() {
    updating = false;
    std::erase_if(timers, [](const std::shared_ptr<Timer>& timer) { return timer->isEnded(); });
    std::move(pending.begin(), pending.end(), std::back_inserter(timers));
    pending.clear();
}

} // namespace haylen::core
