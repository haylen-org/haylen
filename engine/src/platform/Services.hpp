#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Polygon.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "haylen/platform/native/HaylenNative.h"
#include "haylen/port/Services.hpp"

namespace haylen::io {
class Package;
} // namespace haylen::io

namespace haylen::platform {

// The services of the platform as the player reaches them. Every platform runtime, of the engine or of a port, installs the services of its platform by capability once, and each method answers through the service that has the capability or, where the platform registered none, in the one way that the service of `haylen::port` describes. The services live as long as the process, since other threads may still use them while it exits.
class Services final {
  public:
    // Throws `std::invalid_argument` when the platform, the displays, the system or the user data are missing, or when services were installed already.
    static void install(port::Services value);

    // Hands the provisions of the installed services to the runtime plugin of the process, which owns them from then on.
    [[nodiscard]] static std::vector<port::Provision> takeProvisions() noexcept;

    static void initialize();
    static void shutdown() noexcept;
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage();

    [[nodiscard]] static std::vector<Display> getDisplays();
    [[nodiscard]] static std::string getWindowDisplayId();
    [[nodiscard]] static bool hasUnlistedDisplays();
    static void requestEveryScreen(std::function<void(SystemAnswer answer)> callback);
    [[nodiscard]] static math::Rect getWindowFrame();

    [[nodiscard]] static bool hasDesktop() noexcept;
    static void setWindowStyle(const WindowStyle& value);
    static void setWindowBackground(const math::Color& value);
    static void setWindowFrame(const math::Rect& value);
    static void setMousePassthrough(Window::Passthrough mode, std::span<const math::Polygon::Outline> regions);
    static void startWindowDrag();
    static void watchWindow();
    static void updateWindow();
    [[nodiscard]] static HaylenNativeWindow getNativeWindow();

    [[nodiscard]] static math::Insets getSafeAreaInsets();
    [[nodiscard]] static Orientation getOrientation();
    static void lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback);

    static void setStatusBar(Window::StatusBar value);
    [[nodiscard]] static float getStatusBarHeight();
    static void setSystemGestures(Window::SystemGestures value);
    [[nodiscard]] static std::optional<Fold> getFold();
    static void getCutouts(std::vector<math::Rect>& cutouts);

  private:
    // Throws `std::logic_error` before the runtime installed the services, which no runtime of the engine or of a port reaches.
    [[nodiscard]] static const port::Services& getInstalled();
    [[nodiscard]] static bool provides(const port::Services& services, std::string_view service) noexcept;

    static port::Services& installed;
};

} // namespace haylen::platform
