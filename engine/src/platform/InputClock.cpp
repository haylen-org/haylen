#include "haylen/platform/InputClock.hpp"

#include <chrono>

namespace haylen::platform {

std::uint64_t InputClock::now() noexcept {
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch());
    return static_cast<std::uint64_t>(elapsed.count());
}

std::uint64_t InputClock::ago(std::int64_t age) noexcept {
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(now()) - age);
}

double InputClock::toSeconds(std::uint64_t time) noexcept {
    return static_cast<double>(time) * 1.0e-9;
}

} // namespace haylen::platform
