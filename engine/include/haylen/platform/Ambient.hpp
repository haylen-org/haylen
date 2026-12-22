#pragma once

namespace haylen::platform {

// The ambient mode of the screen of a watch, which keeps the app on the screen dimmed and still while the person does not look at it. A screen with few colors in the mode asks the app to draw without gradients and antialiasing, and a screen that can burn in asks it to keep large bright areas off the screen and to move what it shows a little now and then.
struct Ambient {
    bool active = false;
    bool lowBit = false;
    bool burnInProtection = false;

    [[nodiscard]] bool operator==(const Ambient&) const = default;
};

} // namespace haylen::platform
