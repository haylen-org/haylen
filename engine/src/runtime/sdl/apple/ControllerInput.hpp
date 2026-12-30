#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_TV
#include <array>
#include <cstddef>

#include "haylen/input/Key.hpp"
#include "runtime/ControllerRoute.hpp"

namespace haylen::platform::sdl {
class Runtime;
}

namespace haylen::platform::sdl::apple {

// How game controllers and the Siri Remote reach the app on the Apple TV. The root view controller of the window is a `GCEventViewController`, which hands their presses to UIKit only while its `controllerUserInteractionEnabled` is on, and UIKit then turns B and Menu into a press of Menu, the back of the system. That holds only while a press of back goes to the system, at the root of an app that nothing launched, so B or Menu there returns to the Home screen as in every app of the Apple TV. Everywhere else, a launched app included, the presses reach the app only through GameController, so B of a gamepad is a button of the game alone, and the remote posts the keys that UIKit gives its Menu, select and play and pause buttons. While the keyboard of the Apple TV stands, UIKit hears the presses too, since the person types with them and the field that edits lies inside the view of that controller, which would keep them from the keyboard otherwise, and the app hears none of them until the keyboard starts to leave. UIKit gives that keyboard every press until it is gone, so the remote posts them to the app meanwhile, also at the root of the app.
class ControllerInput final {
  public:
    // Watches the remotes that are connected and that connect later, whose buttons post their keys to the runtime while UIKit does not receive them.
    void watch(Runtime& target);

    // Hands the presses of controllers to UIKit only while back goes to the system or the keyboard of the Apple TV stands, which the runtime follows after every frame and which changes only while no button is down.
    void follow();

  private:
    // A button of the remote with the key it posts and whether it posted the press, so its release follows the press.
    struct Button {
        input::Key key = input::Key::Unknown;
        bool fromBackButton = false;
        bool posted = false;
    };

    static constexpr std::size_t kMenu = 0;
    static constexpr std::size_t kSelect = 1;
    static constexpr std::size_t kPlayPause = 2;

    void watchRemote(const void* controller);
    void press(std::size_t index, bool pressed);
    [[nodiscard]] static ControllerRoute::Side getWantedSide();

    // Whether a button is down for GameController or for UIKit, each of which hears only the presses that reach it.
    [[nodiscard]] static bool isButtonDown();

    // The runtime of UIKit, which plays for the whole process once the window opened.
    Runtime* runtime = nullptr;
    ControllerRoute route;
    std::array<Button, 3> buttons{{
        {.key = input::Key::Escape, .fromBackButton = true},
        {.key = input::Key::Enter},
        {.key = input::Key::Pause},
    }};
};

} // namespace haylen::platform::sdl::apple
#endif
