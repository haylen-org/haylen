#include "runtime/GamepadPresses.hpp"

#include <cstddef>
#include <utility>

namespace haylen::platform {

void GamepadPresses::set(input::GamepadButton button, bool value) noexcept {
    const auto slot = static_cast<std::size_t>(button);
    const bool wasDown = std::exchange(down[slot], value);
    if (value && !wasDown) {
        ++presses[slot];
    }
}

void GamepadPresses::copyTo(input::GamepadState& state) const noexcept {
    state.buttons = down;
    state.presses = presses;
}

} // namespace haylen::platform
