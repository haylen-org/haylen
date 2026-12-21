#pragma once

namespace haylen::platform {

// The gestures whose hold leaves an app that another app launched, which the launcher picks in its launch and the launched app turns on or off in `input.returnHold` of its `haylen.json`, such as a game whose held button fires. Escape held on a keyboard, play and pause held on a TV remote, Menu and Options of one gamepad held together and three fingers held still are on by default. The back button of a TV remote held, which leaves an app on the many remotes of Android TV without play and pause, is off by default, since apps take back as a button of their own.
struct ReturnHoldGestures {
    bool escape = true;
    bool playPause = true;
    bool gamepad = true;
    bool fingers = true;
    bool back = false;
};

} // namespace haylen::platform
