#pragma once

#include <TargetConditionals.h>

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

#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/AccessibilityElements.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "platform/RuntimePlugin.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform {

// The services of Apple platforms: the platform, its displays, the screen with its safe area, orientation, status bar, gestures, fold and cutouts where the device has them, the Apple parts of plugins, the accessibility of UIKit and AppKit, the video decoder of AVFoundation and the fonts of CoreText. A Mac adds the desktop of `AppleDesktop` and the windows of its outputs, iPhones and iPads add the outputs of `AppleOutputs` on their external displays, UIKit adds the audio in the background of `AppleBackgroundAudio` and the time to finish in the background of `AppleBackgroundTime`, and LaunchServices and UIKit hand the links that open the app to the app that runs.
class AppleServices final {
  public:
    static void provide(RuntimePlugin& runtime);
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage();

    [[nodiscard]] static std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path);

  private:
    static void launchPlatform();
    static void endProcess();
    [[nodiscard]] static math::Insets getSafeAreaInsets();
    [[nodiscard]] static Orientation getOrientation();
    static void lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback);
    static void setStatusBar(Window::StatusBar value);
    [[nodiscard]] static float getStatusBarHeight();
    static void setSystemGestures(Window::SystemGestures value);
    [[nodiscard]] static std::optional<Fold> getFold();
    static void getCutouts(std::vector<math::Rect>& cutouts);
#if !TARGET_OS_OSX
    [[nodiscard]] static std::optional<std::string> refuseMouseMode(Window::MouseMode value);
#endif
#if TARGET_OS_OSX
    static constexpr std::string_view kName = "macos";
#elif TARGET_OS_TV
    static constexpr std::string_view kName = "tvos";
#else
    static constexpr std::string_view kName = "ios";
#endif

    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    [[nodiscard]] static std::vector<Display> getDisplays();
    [[nodiscard]] static std::string getWindowDisplayId();
    [[nodiscard]] static math::Rect getWindowFrame();
    static void dispatch(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);
    [[nodiscard]] static bool isTreeWanted() noexcept;
    static void showTree(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes);
    static void announce(std::string_view text, bool interrupt);
    // Runs the task on the main thread, the frame thread of Apple platforms, in its next turn.
    static void postToFrameThread(std::function<void()> task);
    [[nodiscard]] static std::filesystem::path getContentStoreDirectory(std::string_view identifier);
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    [[nodiscard]] static std::string openOutput(std::uint32_t number, std::string_view display, const Output::Options& options);
#endif
};

} // namespace haylen::platform
