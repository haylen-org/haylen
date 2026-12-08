#include "haylen/core/StartHolds.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/core/Log.hpp"

namespace haylen::core {

void StartHolds::hold(Options options) {
    if (!options.owner.hasOwner() || options.owner.isEnded()) {
        throw std::invalid_argument("A hold of the start of the app needs an owner that lives, whose end lets the app start.");
    }

    if (options.reason.empty()) {
        throw std::invalid_argument("A hold of the start of the app names what it waits for, which the log shows when its bound passes.");
    }

    if (options.seconds < 0.0) {
        throw std::invalid_argument("A hold of the start of the app keeps it for 0 seconds or more, where 0 holds it until its owner ends.");
    }

    const double until = options.seconds > 0.0 ? clock.getElapsed() + options.seconds : 0.0;
    holds.push_back({.owner = std::move(options.owner), .until = until, .reason = std::move(options.reason)});
}

// A hold whose bound passed lets the app start, and the log says what it waited for, since the app may start without it.
bool StartHolds::isHeld() {
    const double now = clock.getElapsed();
    // clang-format off
    std::erase_if(holds, [now](const Held& held) {
        if (held.owner.isEnded()) {
            return true;
        }

        if (held.until > 0.0 && now >= held.until) {
            Log::warning("The start of the app waited as long as a hold allows for {}, and the app starts without it.", held.reason);
            return true;
        }

        return false;
    });
    // clang-format on
    return !holds.empty();
}

} // namespace haylen::core
