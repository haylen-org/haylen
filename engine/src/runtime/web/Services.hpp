#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Rumble.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/AccessibilityElements.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/web/Outputs.hpp"
#include "runtime/web/Page.hpp"
#include "runtime/web/xr/Runtime.hpp"

namespace haylen::platform::web {

// The services of the web runtime, which reach the page through the page side of `Module.haylenRuntime`: the platform, the screens the page knows, the screen of the page with its safe area, orientation and fold, the mirror of the UI for screen readers, the controllers of the Gamepad API, the windows of the browser that show the outputs of the app on other screens, the video decoder of the browser and the runtime of WebXR. The page, the editor, the bridge, the streams, the outputs and the observer of each report of the system are classes of their own. A page has no desktop, opens no process for a link, since it is the link that opened it, and reads no font of the system.
class Services final {
  public:
    // The services of the runtime on the page, whose window SDL opens, and of the Worker mode, whose window the `OffscreenCanvas` of the worker is.
    static void provideOnPage(RuntimePlugin& runtime);
    static void provideInWorker(RuntimePlugin& runtime);
    static void forwardLog();
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage();

    [[nodiscard]] static std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path);

    // The graphics API of the window, on the page or in the worker of the Worker mode, once the window opened.
    [[nodiscard]] static gpu::Api getGraphicsApi();

  private:
    // The folder of the file system of the module that holds the package of a release or of the web app of a CMake project.
    static constexpr std::string_view kBundleFolder = "/app";

    // The zipped package that the page hands over, which `HaylenRuntime` of the runtime script writes before the app starts.
    static constexpr std::string_view kPagePackage = "/package.zip";

    static void provide(RuntimePlugin& runtime, const std::shared_ptr<Page>& page, port::Provision window);
    static void provideXr(RuntimePlugin& runtime, const std::shared_ptr<xr::Runtime>& xr);
    static void endProcess();
    static void followRawMouseOnPage(bool raw);
    static void followRawMouseInWorker(bool raw);

    // The sentence of `HaylenRuntime.appRefusal`, why the app that starts with the page cannot load.
    [[nodiscard]] static std::string describeRefusal(const core::Json& refusal);
    [[nodiscard]] static math::Insets getSafeAreaInsets();
    [[nodiscard]] static Orientation getOrientation();
    static void setStatusBar(Window::StatusBar value);
    [[nodiscard]] static float getStatusBarHeight();
    static void setNavigationBarVisible(bool value);
    static void setSystemGestures(Window::SystemGestures value);
    [[nodiscard]] static std::optional<Fold> getFold();
    static void getCutouts(std::vector<math::Rect2D>& cutouts);
    [[nodiscard]] static math::Rect2D getWindowFrame();
    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getAppGroupFolder(std::string_view group);
    static void persistUserData();
    [[nodiscard]] static std::string getUserDataRefusal();
    [[nodiscard]] static SystemInfo getSystemInfo();
    [[nodiscard]] static bool isTreeWanted() noexcept;
    static void showTree(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes);
    [[nodiscard]] static bool isOutputTreeWanted(std::uint32_t output) noexcept;
    static void showOutputTree(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes);
    static void announce(std::string_view text, bool interrupt);
    static void pollGamepads(std::span<input::GamepadState> states);
    static void rumbleGamepad(std::size_t slot, const Rumble& rumble);
    static void setGamepadMotion(input::GamepadMotion::Sensors sensors);
    [[nodiscard]] static std::string openOutput(Outputs& webOutputs, std::uint32_t number, std::string_view display, const Output::Options& options);
};

} // namespace haylen::platform::web
