#pragma once

#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <string_view>

#include "haylen/math/Insets.hpp"

namespace haylen::platform {

// What the overlays of plugins, the native views that plugins place over the app, tell the engine: the screen edges they reserve, by the key of each view in the units that the system gives the window, points on Apple platforms and the web and pixels of the window on Android, and how many of them cover the app, such as full screen ads and sign-in forms. Native code calls it from any thread, and the engine reads it on the frame thread once per frame.
class NativeOverlays final {
  public:
    // The framebuffer pixels in each unit that the system gives the window at the moment of the call, which the runtime of the process reads from its window.
    using Scale = float (*)() noexcept;

    explicit NativeOverlays(Scale value) noexcept;

    // Reserves the edges that the view named by `key` takes, replacing its earlier reservation. Negative insets reserve nothing.
    void reserveInsets(std::string_view key, const math::Insets& insets);
    void releaseInsets(std::string_view key);

    // The largest reservation on each edge, in framebuffer pixels at the scale that the window has now.
    [[nodiscard]] math::Insets getReservedInsets() const;

    // Counts the native UI that covers the app. Every `coverApp` takes its own `uncoverApp`, and an `uncoverApp` without one is logged and ignored.
    void coverApp();
    void uncoverApp();
    [[nodiscard]] bool isAppCovered() const;

  private:
    Scale scale;
    mutable std::mutex mutex;
    std::map<std::string, math::Insets, std::less<>> reservations;
    int covers = 0;
};

} // namespace haylen::platform
