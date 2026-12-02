#pragma once

#include <optional>

#include "haylen/math/Color.hpp"
#include "haylen/platform/Orientation.hpp"

namespace haylen::port {

// The screen that asks the person to turn the device, on a platform whose system may turn and resize the window of an app with the device and the person, whatever orientations the app takes, as iPadOS always does and Android does on large screens. A port registers it only for such a platform, and while the system leaves the shape of the window free, the engine fits the design of an app of one orientation into a window of the other shape, and covers the window with this screen while such a window fills its screen, where only turning the device gives the app its shape. The engine treats a platform without it as one whose windows take the orientations of the app, as the windows of phones do.
class TurnScreenService {
  public:
    // What the screen shows: the orientation that the person turns the device to, over the background of the splash of the app and its background while the system uses dark colors.
    struct Request {
        platform::Orientation orientation = platform::Orientation::Landscape;
        math::Color background = math::Color::black();
        std::optional<math::Color> darkBackground;
    };

    TurnScreenService() = default;
    TurnScreenService(const TurnScreenService&) = delete;
    TurnScreenService& operator=(const TurnScreenService&) = delete;
    virtual ~TurnScreenService() = default;

    // Whether the system leaves the shape of the window free now, which may change while the app runs, such as when a foldable device opens its large screen.
    [[nodiscard]] virtual bool isWindowShapeFree() = 0;

    // Whether the window covers its whole screen, so the person gives it another shape only by turning the device.
    [[nodiscard]] virtual bool isWindowFillingScreen() = 0;

    // Covers the window with the screen, which takes the input of the pointer and the touches until it hides, or replaces what it shows.
    virtual void show(const Request& value) = 0;
    virtual void hide() = 0;
};

} // namespace haylen::port
