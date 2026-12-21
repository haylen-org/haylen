#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/ScreenRequest.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/AccessibilityElements.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "platform/RuntimePlugin.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform {

// The services of the web runtime, which reach the page through the page side of `Module.haylenRuntime`: the platform, the screens the page knows, the screen of the page with its safe area, orientation and fold, the web parts of plugins, the mirror of the UI for screen readers, the controllers of the Gamepad API, the windows of the browser that show the outputs of the app on other screens and the video decoder of the browser. A page has no desktop, opens no process for a link, since it is the link that opened it, and reads no font of the system.
class WebServices final {
  public:
    // The services of the runtime on the page, whose window SDL opens, and of the Worker mode, whose window the `OffscreenCanvas` of the worker is.
    static void provideOnPage(RuntimePlugin& runtime);
    static void provideInWorker(RuntimePlugin& runtime);
    static void forwardLog();
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage();

    [[nodiscard]] static std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path);

  private:
    // The folder of the file system of the module that holds the package of a release or of the web app of a CMake project.
    static constexpr std::string_view kBundleFolder = "/app";

    static void provide(RuntimePlugin& runtime, port::Provision window);
    static void launchPlatform();
    static void endProcess();
    [[nodiscard]] static math::Insets getSafeAreaInsets();
    [[nodiscard]] static Orientation getOrientation();
    static void lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback);
    static void setStatusBar(Window::StatusBar value);
    [[nodiscard]] static float getStatusBarHeight();
    static void setSystemGestures(Window::SystemGestures value);
    [[nodiscard]] static std::optional<Fold> getFold();
    static void getCutouts(std::vector<math::Rect2D>& cutouts);
    [[nodiscard]] static math::Rect2D getWindowFrame();
    [[nodiscard]] static std::vector<std::string> getNativePlugins();
    static void dispatch(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);
    static void cancel(std::uint64_t id);
    static void openScreen(const ScreenRequest& request);
    static void cancelScreen(std::uint64_t id);
    static void reportError(std::string_view report);
    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    static void persistUserData();
    [[nodiscard]] static std::string getUserDataRefusal();
    [[nodiscard]] static SystemInfo getSystemInfo();
    [[nodiscard]] static bool isTreeWanted() noexcept;
    static void showTree(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes);
    static void announce(std::string_view text, bool interrupt);
    static void pollGamepads(std::span<input::GamepadState> states);
    static void rumbleGamepad(std::size_t slot, float low, float high, float seconds);
    static void setGamepadMotion(input::GamepadMotion::Sensors sensors);
    [[nodiscard]] static std::string openOutput(std::uint32_t number, std::string_view display, const Output::Options& options);
    static void awaitPointerLock(std::function<void(SystemAnswer answer)> answer);
};

} // namespace haylen::platform
