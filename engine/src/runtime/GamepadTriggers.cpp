#include "runtime/GamepadTriggers.hpp"

#include <algorithm>
#include <cstddef>

#include "haylen/input/GamepadAxis.hpp"

namespace haylen::platform {

void GamepadTriggers::set(Side side, float value) noexcept {
    Way& way = ways[static_cast<std::size_t>(side)];
    way.current = value;
    way.lowest = std::min(way.lowest, value);
    way.highest = std::max(way.highest, value);
}

void GamepadTriggers::take(input::GamepadState& state) noexcept {
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftTrigger)] = ways[static_cast<std::size_t>(Side::Left)].take();
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightTrigger)] = ways[static_cast<std::size_t>(Side::Right)].take();
}

// The end that lies farther from the last frame is the one that the app would miss, and a trigger that only moved one way is at that end already.
float GamepadTriggers::Way::take() noexcept {
    shown = highest - shown > shown - lowest ? highest : lowest;
    lowest = current;
    highest = current;
    return shown;
}

} // namespace haylen::platform
