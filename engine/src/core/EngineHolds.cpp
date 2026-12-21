#include "haylen/core/EngineHolds.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/core/BackgroundTasks.hpp"

namespace haylen::core {

// The wake runs outside the lock, since the platform runtime may read the holds from it.
void EngineHolds::hold(std::string reason, Lifetime owner) {
    if (!owner.hasOwner() || owner.isEnded()) {
        throw std::invalid_argument("A hold of the engine needs an owner that has not ended, whose end lets the engine stop.");
    }

    if (reason.empty()) {
        throw std::invalid_argument("A hold of the engine needs a reason, the word that tells the app why it runs, such as \"car\".");
    }

    std::function<void()> wakeNow;
    {
        const std::scoped_lock lock(mutex);
        holds.push_back({.reason = std::move(reason), .owner = std::move(owner)});
        wakeNow = wake;
    }

    if (wakeNow) {
        wakeNow();
    }
}

bool EngineHolds::isHeld() {
    const std::scoped_lock lock(mutex);
    dropEnded();
    return !holds.empty();
}

// The holds of background tasks give way to any other hold, so an app that a background task started runs its full entry once anything else needs it.
std::string EngineHolds::getReason() {
    const std::scoped_lock lock(mutex);
    dropEnded();
    const auto other = std::ranges::find_if(holds, [](const Held& held) { return held.reason != BackgroundTasks::kLaunchReason; });
    if (other != holds.end()) {
        return other->reason;
    }

    return holds.empty() ? std::string() : holds.front().reason;
}

void EngineHolds::setWake(std::function<void()> value) {
    const std::scoped_lock lock(mutex);
    wake = std::move(value);
}

void EngineHolds::dropEnded() {
    std::erase_if(holds, [](const Held& held) { return held.owner.isEnded(); });
}

} // namespace haylen::core
