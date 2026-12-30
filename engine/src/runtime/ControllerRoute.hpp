#pragma once

#include <cstdint>

namespace haylen::platform {

// Which side of a system that shares the controllers with the app hears their buttons, such as UIKit on the Apple TV. The side changes only while no button is down, so the side that heard a press also hears its release. A change in the middle of a press would leave the button down for the side that stops hearing, which then takes the next press for the same one.
class ControllerRoute final {
  public:
    // The app hears every button, the system hears them for its back button at the root screen of the app, or the keyboard of the system types with them while a field edits.
    enum class Side : std::uint8_t { App, System, Keyboard };

    // Moves to the side once no button is down.
    void follow(Side wanted, bool buttonDown) noexcept;

    // Whether the app itself takes a press that goes down now, from the driver of the controllers instead of the system: on its own side, and on every side while the keyboard of the system leaves the screen, since the system gives each press to that keyboard until it is gone. A press of the button that goes back stays with the system where the system takes it.
    [[nodiscard]] bool takesPress(bool goesBack, bool keyboardLeaving, bool backToSystem) const noexcept;

    [[nodiscard]] Side getSide() const noexcept {
        return side;
    }

  private:
    Side side = Side::App;
};

} // namespace haylen::platform
