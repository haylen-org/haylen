#pragma once

#include <TargetConditionals.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/NativeHandlesClient.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/DeviceScreenService.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "runtime/RuntimePlugin.hpp"

namespace haylen::platform::apple {

// The services of Apple platforms: the application around the window of SDL, the platform, its displays, the screen with its safe area, orientation, status bar, gestures, fold and cutouts where the device has them, the Apple parts of plugins, the accessibility of UIKit and AppKit, the video decoder of AVFoundation, the fonts of CoreText and the route of the audio output of `AudioRoute` with its headphones. A Mac adds the desktop of `Desktop` and the windows of its outputs, iPhones and iPads add the outputs of `Outputs` on their external displays, UIKit adds the speakers of that route, the audio in the background of `BackgroundAudio` and the time to finish in the background of `BackgroundTime`, and LaunchServices and UIKit hand the links that open the app to the app that runs.
class Services final {
  public:
    static void provide(RuntimePlugin& runtime);
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage();

    // Opens the folder `licenses` of the app with the notices of what it ships.
    [[nodiscard]] static std::shared_ptr<io::Package> openNotices();

    // The App Clip when the bundle declares one with its key `NSAppClip`, which only an App Clip of iOS holds, or else the app.
    [[nodiscard]] static core::Engine::AppVariant getAppVariant();

    [[nodiscard]] static std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path);

  private:
    static void launchPlatform();
    // The screen of the device: its safe area, and on iPhones and iPads its orientation, status bar, gestures, fold and cutouts, whose instances the runtime keeps for the view controller of the window.
    [[nodiscard]] static DeviceScreenService::Functions describeScreen(RuntimePlugin& runtime);
    [[nodiscard]] static math::Insets getSafeAreaInsets();
    [[nodiscard]] static NativeHandlesClient::Handles getNativeHandles();
#if TARGET_OS_OSX
    static void getCutouts(std::vector<math::Rect2D>& cutouts);
#endif
#if !TARGET_OS_OSX
    [[nodiscard]] static std::optional<std::string> refuseMouseMode(Window::MouseMode value);
    static void setButtonGestures(Window::SystemGestures value);
#endif
#if TARGET_OS_OSX
    static constexpr std::string_view kName = "macos";
#elif TARGET_OS_TV
    static constexpr std::string_view kName = "tvos";
#else
    static constexpr std::string_view kName = "ios";
#endif

    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getCacheFolder(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getAppGroupFolder(std::string_view group);
#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
    [[nodiscard]] static SystemAnswer getAppGroupAccess(std::string_view group);
#endif
#if !TARGET_OS_OSX
    [[nodiscard]] static math::Rect2D getWindowFrame();
#endif
    // Runs the task on the main thread, the frame thread of Apple platforms, in its next turn.
    static void postToFrameThread(std::function<void()> task);
    [[nodiscard]] static std::filesystem::path getContentStoreDirectory(std::string_view identifier);
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    [[nodiscard]] static gpu::Surface describeOutputSurface();
#endif
};

} // namespace haylen::platform::apple
