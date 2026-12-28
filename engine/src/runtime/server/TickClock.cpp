#include "runtime/server/TickClock.hpp"

namespace haylen::platform::server {

TickClock::Tick TickClock::end(Time ended, std::chrono::steady_clock::duration period) noexcept {
    next += period;
    Tick tick{.late = ended > next};
    if (ended - next > kMaxBehind) {
        tick.skipped = (ended - next) / period;
        next += tick.skipped * period;
    }

    return tick;
}

} // namespace haylen::platform::server
