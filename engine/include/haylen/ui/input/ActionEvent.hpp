#pragma once

#include "haylen/ui/NavigationInput.hpp"

namespace haylen::ui {

// A navigation action of the UI, such as `uiAccept` or `uiLeft`, that goes down or up from whatever device the player presses it with, as the layers of the UI hear it.
struct ActionEvent {
    NavigationInput::Action action = NavigationInput::Action::Accept;
    bool down = true;

    // Whether the router takes the action away from a layer that heard it go down, since a layer below took the press. The action reads as up.
    bool cancelled = false;
};

} // namespace haylen::ui
