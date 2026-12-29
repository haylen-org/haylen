#include "haylen/core/Tween.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>

#include "haylen/core/Timeline.hpp"

namespace haylen::core {

debug::ObjectCounter& Tween::counter = *new debug::ObjectCounter("Tween", debug::ObjectCounter::Kind::Native);

void Tween::setDelay(double seconds) {
    if (!(seconds >= 0.0)) {
        throw std::invalid_argument("A tween delay cannot be negative.");
    }

    delay = seconds;
    delayLeft = seconds;
}

void Tween::setRepeatCount(int count) noexcept {
    repeatCount = count;
}

void Tween::setRepeatDelay(float seconds) {
    if (!(seconds >= 0.0F)) {
        throw std::invalid_argument("A tween repeat delay cannot be negative.");
    }

    repeatDelay = seconds;
}

void Tween::setTimeScale(float value) {
    if (!(value >= 0.0F && std::isfinite(value))) {
        throw std::invalid_argument("A tween time scale must be a finite number of 0 or more.");
    }

    timeScale = value;
    if (parent != nullptr) {
        parent->updateDuration();
    }
}

void Tween::setTag(std::string value) {
    if (manager != nullptr) {
        throw std::logic_error("The tag of a tween is fixed once it plays.");
    }

    tag = std::move(value);
}

Tween::Callbacks& Tween::getCallbacks() {
    if (!callbacks) {
        callbacks = std::make_shared<Callbacks>();
    }

    return *callbacks;
}

ProcessMode Tween::resolveProcessMode() const {
    return processMode == ProcessMode::Inherit && parentMode ? parentMode() : processMode;
}

double Tween::getTotalDuration() const noexcept {
    if (repeatCount < 0) {
        return std::numeric_limits<double>::infinity();
    }

    const double repeats = repeatCount;
    return static_cast<double>(getDuration()) * (repeats + 1.0) + static_cast<double>(repeatDelay) * repeats;
}

Tween::Position Tween::locate(double totalTime) const noexcept {
    const float loopLength = getDuration();
    const double period = static_cast<double>(loopLength) + static_cast<double>(repeatDelay);
    if (period <= 0.0) {
        return {};
    }

    // A loop without an end, such as the one of a timeline that holds a tween that repeats forever, is the only one.
    if (std::isinf(period)) {
        return {.loop = 0, .time = static_cast<float>(totalTime)};
    }

    // The last loop of a tween that repeats forever stays below the largest int, so a step to the loop after it never overflows.
    const int lastLoop = repeatCount < 0 ? std::numeric_limits<int>::max() - 1 : repeatCount;
    const auto loop = static_cast<int>(std::min(std::floor(totalTime / period), static_cast<double>(lastLoop)));
    const auto inside = static_cast<float>(std::min(totalTime - static_cast<double>(loop) * period, static_cast<double>(loopLength)));
    return {.loop = loop, .time = loopMode == tweens::LoopMode::PingPong && loop % 2 == 1 ? loopLength - inside : inside};
}

float Tween::getLoopStart(int loop) const noexcept {
    return loopMode == tweens::LoopMode::PingPong && loop % 2 == 1 ? getDuration() : 0.0F;
}

float Tween::getLoopEnd(int loop) const noexcept {
    return loopMode == tweens::LoopMode::PingPong && loop % 2 == 1 ? 0.0F : getDuration();
}

float Tween::getProgress() const noexcept {
    const double total = getTotalDuration();
    if (std::isinf(total)) {
        const float loopLength = getDuration();
        return loopLength > 0.0F ? locate(time).time / loopLength : 1.0F;
    }

    return total > 0.0 ? static_cast<float>(time / total) : 1.0F;
}

float Tween::getRenderedProgress() const noexcept {
    const float loopLength = getDuration();
    return loopLength > 0.0F ? locate(time).time / loopLength : 1.0F;
}

void Tween::prepare() {}

void Tween::endChildren(bool) {}

bool Tween::cancelTarget(const Lifetime&) {
    return false;
}

void Tween::yieldTo(const PropertyTween&) {}

void Tween::releasePlayback() noexcept {}

void Tween::discard() noexcept {
    cancelled = true;
    manager = nullptr;
    callbacks.reset();
    finished.clear();
}

void Tween::render(double totalTime, bool silent) {
    if (cancelled) {
        return;
    }

    const std::shared_ptr<const Callbacks> events = callbacks;
    if (!rendered) {
        rendered = true;
        prepare();

        if (cancelled) {
            return;
        }
    }

    const double total = getTotalDuration();
    const double target = std::clamp(totalTime, 0.0, total);
    const double previous = time;
    const bool forward = target >= previous;
    const Position left = locate(previous);
    const Position entered = locate(target);
    time = target;

    if (!started && forward && !silent) {
        started = true;

        if (events && events->start) {
            events->start();
        }

        if (cancelled) {
            return;
        }
    }

    // A loop that is left renders to its edge first, so a timeline finishes its tweens and callbacks before the next loop begins. The previous time of a loop that was just entered lies outside it, so callbacks on its edge run.
    const bool incremental = loopMode == tweens::LoopMode::Incremental;
    const float loopLength = getDuration();
    float previousInLoop = atStart && forward ? -1.0F : left.time;
    if (entered.loop != left.loop) {
        const float leftEdge = forward ? getLoopEnd(left.loop) : getLoopStart(left.loop);
        renderLoop(leftEdge, previousInLoop, incremental ? left.loop : 0, silent);

        if (cancelled) {
            return;
        }

        // The loops count in 64 bits, so the step past the last loop of a tween that repeats as often as an int holds never overflows.
        const int direction = forward ? 1 : -1;
        const std::int64_t reported = std::abs(entered.loop - left.loop) > kMaxLoopCalls ? entered.loop - direction * (kMaxLoopCalls - 1) : left.loop + direction;
        const std::int64_t past = static_cast<std::int64_t>(entered.loop) + direction;
        for (std::int64_t loop = reported; loop != past && !silent && events && events->loop; loop += direction) {
            events->loop(static_cast<int>(loop));

            if (cancelled) {
                return;
            }
        }

        // Unless the loop turns around, the new loop begins at the other edge, so everything rewinds there silently first.
        const float edge = forward ? getLoopStart(entered.loop) : getLoopEnd(entered.loop);
        if (loopMode != tweens::LoopMode::PingPong) {
            renderLoop(edge, leftEdge, incremental ? entered.loop : 0, true);

            if (cancelled) {
                return;
            }
        }

        previousInLoop = edge > 0.0F ? loopLength + 1.0F : -1.0F;
    }

    renderLoop(entered.time, previousInLoop, incremental ? entered.loop : 0, silent);

    if (cancelled) {
        return;
    }

    atStart = target <= 0.0 && (silent || !forward);

    if (!silent && events && events->update) {
        events->update(getRenderedProgress());

        if (cancelled) {
            return;
        }
    }

    // A tween completes when it reaches its end in the direction it plays, and it stops counting as complete once it moves away.
    const bool atEnd = !std::isinf(total) && (reversed ? target <= 0.0 : target >= total);
    const bool arrived = atEnd && !completed;
    completed = atEnd;

    if (!arrived) {
        return;
    }

    // Waiters hear of the completion before the `complete` callback runs, so a callback that cancels the tween never turns its completion into a cancel.
    finished.emit(true);

    if (cancelled) {
        return;
    }

    if (!silent && events && events->complete) {
        events->complete();

        if (cancelled) {
            return;
        }
    }

    if (autoRemove && parent == nullptr) {
        end(Ending::Completed);
    }
}

void Tween::advance(double seconds) {
    stepped = true;
    double step = seconds * static_cast<double>(timeScale);
    if (!reversed && delayLeft > 0.0) {
        delayLeft -= step;
        if (delayLeft > 0.0) {
            return;
        }

        step = -delayLeft;
        delayLeft = 0.0;
    }

    render(time + (reversed ? -step : step), false);
}

void Tween::play() {
    reversed = false;
    paused = false;
    completed = !std::isinf(getTotalDuration()) && time >= getTotalDuration() && rendered;
}

void Tween::pause() noexcept {
    paused = true;
}

void Tween::resume() noexcept {
    paused = false;
}

void Tween::restart() {
    if (cancelled) {
        return;
    }

    delayLeft = delay;
    started = false;
    completed = false;
    reversed = false;
    paused = false;
    render(0.0, true);
}

void Tween::reverse() {
    reversed = true;
    paused = false;
    delayLeft = 0.0;
    completed = time <= 0.0;
}

void Tween::seek(double seconds) {
    if (std::isnan(seconds)) {
        throw std::invalid_argument("A tween cannot seek to a time that is not a number.");
    }

    if (cancelled) {
        return;
    }

    delayLeft = 0.0;
    double target = std::max(seconds, 0.0);
    if (std::isinf(getTotalDuration()) && !std::isinf(getDuration())) {
        const double period = static_cast<double>(getDuration()) + static_cast<double>(repeatDelay);
        target = static_cast<double>(locate(time).loop) * period + std::min(target, static_cast<double>(getDuration()));
    }

    render(target, true);
}

void Tween::setProgress(float value) {
    const float clamped = std::clamp(value, 0.0F, 1.0F);
    const double total = std::isinf(getTotalDuration()) ? static_cast<double>(getDuration()) : getTotalDuration();
    seek(std::isinf(total) ? 0.0 : static_cast<double>(clamped) * total);
}

void Tween::complete() {
    complete(Completion{});
}

void Tween::complete(const Completion& completion) {
    if (cancelled || std::isinf(getTotalDuration())) {
        return;
    }

    delayLeft = 0.0;
    render(reversed ? 0.0 : getTotalDuration(), !completion.callbacks);
}

void Tween::cancel() {
    end(completed ? Ending::Removed : Ending::Cancelled);
}

void Tween::end(Ending ending) {
    if (cancelled) {
        return;
    }

    const std::shared_ptr<Tween> keepAlive = weak_from_this().lock();
    cancelled = true;
    endChildren(ending != Ending::Cancelled);

    // A cancelled tween belongs to no timeline, so nothing reaches a timeline that may go away before the tween does.
    if (Timeline* timeline = std::exchange(parent, nullptr); timeline != nullptr) {
        timeline->remove(*this);
    }

    // The finished signal always fires unless it just reported the completion, so a script waiting on it resumes even when the `cancel` callback fails. A cancelled tween never calls anything again, so it lets go of its callbacks, its listeners and what it played with.
    const std::shared_ptr<const Callbacks> events = std::exchange(callbacks, nullptr);
    releasePlayback();

    std::exception_ptr failure;
    try {
        if (ending == Ending::Cancelled && events && events->cancel) {
            events->cancel();
        }
    } catch (...) {
        failure = std::current_exception();
    }

    if (ending != Ending::Completed) {
        finished.emit(false);
    }

    finished.clear();

    if (failure) {
        std::rethrow_exception(failure);
    }
}

} // namespace haylen::core
