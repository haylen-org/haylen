#pragma once

#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"

namespace haylen::ui {

// A key that goes down, repeats or goes up, as the layers of the UI hear it.
struct KeyEvent {
    input::Key key = input::Key::Unknown;
    bool down = true;
    bool repeat = false;
    input::KeyModifiers modifiers{};

    // Whether the plain on-screen keyboard typed the key, and whether the back button of the platform pressed it, such as the Menu button of the Apple TV remote or the back of Android, which reaches the app as escape.
    bool typedOnScreen = false;
    bool fromBackButton = false;

    // Whether the router takes the key away from a layer that heard it go down, since a layer below took the press. The key reads as up.
    bool cancelled = false;
};

} // namespace haylen::ui
