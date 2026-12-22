#pragma once

#include <optional>

namespace haylen::platform::android {

// Decides when the frame thread of Android plays the app. A resumed activity with a window draws a frame for each refresh of the display, also while a dialog or the notification shade has the focus of its window, and so does a display of a plugin while it shows the app, such as a car display, with or without an activity. A watch in the ambient mode draws only the frames that the runtime plays when the mode changes and when the system asks for an update. Otherwise the app draws nothing, but a started app ticks ten times a second, so its event loop, timers and callbacks go on under another activity, in the background and without an activity. Times are seconds of the monotonic clock. It compiles on every platform, so the tests of every host check it.
class FramePacer final {
  public:
    static constexpr double kTickSeconds = 0.1;

    void setResumed(bool value) noexcept {
        resumed = value;
    }

    void setWindow(bool value) noexcept {
        window = value;
    }

    // Whether a display that a plugin provides shows the app now.
    void setDisplayShown(bool value) noexcept {
        displayShown = value;
    }

    // Whether the screen of a watch is in the ambient mode.
    void setAmbient(bool value) noexcept {
        ambient = value;
    }

    // Whether the app shows on the screen of a watch in the ambient mode, where the runtime plays its frames itself.
    [[nodiscard]] bool isAmbientShown() const noexcept {
        return resumed && window && ambient;
    }

    // Whether the app plays, from its first frame until it ends.
    void setStarted(bool value) noexcept {
        started = value;
    }

    [[nodiscard]] bool isDrawing() const noexcept {
        return (resumed && window && !ambient) || displayShown;
    }

    // Whether the tick of a paused app is due at the time, which then schedules the next one.
    [[nodiscard]] bool takeTick(double now) noexcept;

    // How many milliseconds the frame thread may wait for messages until the next tick, or -1 while the app does not tick.
    [[nodiscard]] int getWaitMilliseconds(double now) const noexcept;

    // The seconds since the frame or the tick before, which the first one counts as none.
    [[nodiscard]] double takeElapsed(double now) noexcept;

  private:
    [[nodiscard]] bool isTicking() const noexcept {
        return started && !resumed && !displayShown;
    }

    std::optional<double> last;
    double nextTick = 0.0;
    bool resumed = false;
    bool window = false;
    bool displayShown = false;
    bool ambient = false;
    bool started = false;
};

} // namespace haylen::platform::android
