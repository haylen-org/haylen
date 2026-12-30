#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_TV
#include "runtime/ControllerRoute.hpp"

namespace haylen::platform::sdl::apple {

// How game controllers and the Siri Remote reach the app on the Apple TV. The root view controller of the window is a `GCEventViewController`, which hands the presses of gamepads to UIKit only while its `controllerUserInteractionEnabled` is on, and UIKit then turns B and Menu into a press of Menu, the back of the system. That holds only while a press of back goes to the system, at the root of an app that nothing launched, so B or Menu there returns to the Home screen as in every app of the Apple TV. Everywhere else, a launched app included, a gamepad reaches the app only through GameController, so B is a button of the game alone. While the keyboard of the Apple TV stands, UIKit hears the presses too, since the person types with them and the field that edits lies inside the view of that controller, which would keep them from the keyboard otherwise, and the app hears none of them.
// UIKit hands the view of the app the Menu, select and play and pause buttons of the remote whatever that property says, and GameController reports the same presses again. So UIKit alone makes their keys, and nothing here takes a key from GameController.
class ControllerInput final {
  public:
    // Hands the presses of controllers to UIKit only while back goes to the system or the keyboard of the Apple TV stands, which the runtime follows after every frame and which changes only while no button is down.
    void follow();

  private:
    [[nodiscard]] static ControllerRoute::Side getWantedSide();

    // Whether a button is down for GameController or for UIKit, each of which hears only the presses that reach it.
    [[nodiscard]] static bool isButtonDown();

    ControllerRoute route;
};

} // namespace haylen::platform::sdl::apple
#endif
