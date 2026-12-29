#pragma once

#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"

namespace haylen::platform {

// The buttons of one connected gamepad as its platform reports each of their changes, which counts every press, so a tap that begins and ends between two frames still reaches the app. Whether a button is down and how many times it was pressed come from the same changes, so the two never disagree.
class GamepadPresses final {
  public:
    void set(input::GamepadButton button, bool down) noexcept;

    // Keeps the presses from the app while the keyboard of the system types with them, so every button reads as up and no press counts.
    void setMuted(bool value) noexcept {
        muted = value;
    }

    // Writes the buttons that are down and the counts of their presses.
    void copyTo(input::GamepadState& state) const noexcept;

  private:
    decltype(input::GamepadState::buttons) down{};
    decltype(input::GamepadState::presses) presses{};
    bool muted = false;
};

} // namespace haylen::platform
