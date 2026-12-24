#include "timers/TimersService.hpp"

#include <cmath>
#include <format>
#include <functional>
#include <memory>
#include <utility>

#include "core/ParentMode.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/HeldCallback.hpp"
#include "haylen/core/TimerScheduler.hpp"

namespace haylen::timers {

// The callback and the parent are held before anything can fail, so a refused timer releases them too.
HaylenHandle TimersService::after(double seconds, HaylenCallback fired, const TimersClient::Options& options) {
    std::function<core::ProcessMode()> parentMode = core::ParentMode::follow(options.parent);
    std::function<void()> run = makeRun(fired, next, seconds, options.owner);
    const core::TimerScheduler::Options scheduled = toScheduled(options, std::move(parentMode));
    return keep(timers.after(seconds, std::move(run), scheduled));
}

HaylenHandle TimersService::every(double seconds, HaylenCallback fired, const TimersClient::Options& options) {
    std::function<core::ProcessMode()> parentMode = core::ParentMode::follow(options.parent);
    std::function<void()> run = makeRun(fired, next, seconds, options.owner);
    if (options.count == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A repeating timer needs a positive count, or -1 to repeat until it is cancelled.");
    }

    const core::TimerScheduler::Options scheduled = toScheduled(options, std::move(parentMode));
    return keep(timers.every(seconds, std::move(run), options.count, scheduled));
}

void TimersService::cancel(HaylenHandle timer) {
    find(timer).disconnect();
    started.erase(timer);
}

void TimersService::pause(HaylenHandle timer) {
    find(timer).setBlocked(true);
}

void TimersService::resume(HaylenHandle timer) {
    find(timer).setBlocked(false);
}

bool TimersService::isActive(HaylenHandle timer) noexcept {
    const auto found = started.find(timer);
    return found != started.end() && found->second.isConnected();
}

bool TimersService::isPaused(HaylenHandle timer) noexcept {
    const auto found = started.find(timer);
    return found != started.end() && found->second.isConnected() && found->second.isBlocked();
}

std::uint32_t TimersService::getCount() noexcept {
    return static_cast<std::uint32_t>(timers.size());
}

void TimersService::forgetEnded() {
    std::erase_if(started, [](const auto& entry) { return !entry.second.isConnected(); });
}

// The callback lives in the function of the timer, so the scheduler releases it on the frame thread once the timer ended, whichever way it ended, and the end of the owner releases it at once.
std::function<void()> TimersService::makeRun(HaylenCallback fired, HaylenHandle id, double seconds, HaylenOwner owner) {
    core::ContractCallback held(fired);
    if (!held.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A timer needs a callback.");
    }

    if (!std::isfinite(seconds)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A timer needs a finite number of seconds.");
    }

    const auto callback = std::make_shared<core::HeldCallback>(lifetimes->toLifetime(owner), std::move(held));

    // clang-format off
    return [callback, id] {
        const HaylenTimersTimersFired arguments = TimersClient::Fired::toC({.timer = id, .next = nullptr});
        callback->invoke(arguments.header);
    };
    // clang-format on
}

core::TimerScheduler::Options TimersService::toScheduled(const TimersClient::Options& options, std::function<core::ProcessMode()> parentMode) const {
    return {.processMode = options.processMode, .parentMode = std::move(parentMode), .unscaled = options.unscaled, .owner = lifetimes->toLifetime(options.owner)};
}

HaylenHandle TimersService::keep(core::Connection connection) {
    const HaylenHandle id = next++;
    started.emplace(id, std::move(connection));
    return id;
}

core::Connection& TimersService::find(HaylenHandle timer) {
    const auto found = started.find(timer);
    if (found == started.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The timer {} ended or was never started.", timer));
    }

    return found->second;
}

} // namespace haylen::timers
