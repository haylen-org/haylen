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

#include "haylen/io/PackageReader.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/port/Services.hpp"
#include "platform/NativeVideoDecoder.hpp"

namespace haylen::platform {

// The services of Apple platforms: the platform, its displays, the screen with its safe area, orientation, status bar, gestures, fold and cutouts where the device has them, the Apple parts of plugins, the accessibility of UIKit and AppKit, the video decoder of AVFoundation and the fonts of CoreText. A Mac adds the desktop of `AppleDesktopService`, UIKit adds the audio in the background of `AppleBackgroundAudio`, and LaunchServices and UIKit hand the links that open the app to the app that runs.
class AppleServices final : public port::PlatformService, public port::DisplayService, public port::ScreenService, public port::BridgeService {
  public:
    [[nodiscard]] static port::Services create();
    void initialize() override;
    void shutdown() noexcept override;
    [[nodiscard]] std::shared_ptr<io::Package> openBundledPackage() override;

    [[nodiscard]] std::vector<Display> getDisplays() override;
    [[nodiscard]] std::string getWindowDisplayId() override;
    [[nodiscard]] bool hasUnlistedDisplays() override;
    void requestEveryScreen(std::function<void(SystemAnswer answer)> callback) override;
    [[nodiscard]] math::Rect getWindowFrame() override;

    [[nodiscard]] math::Insets getSafeAreaInsets() override;
    [[nodiscard]] Orientation getOrientation() override;
    void lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback) override;
    void setStatusBar(Window::StatusBar value) override;
    [[nodiscard]] float getStatusBarHeight() override;
    void setSystemGestures(Window::SystemGestures value) override;
    [[nodiscard]] std::optional<Fold> getFold() override;
    void getCutouts(std::vector<math::Rect>& cutouts) override;

    [[nodiscard]] std::vector<std::string> getNativePlugins() override;
    void dispatch(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) override;
    void cancel(std::uint64_t id) override;
    void openScreen(const ScreenRequest& request) override;
    void cancelScreen(std::uint64_t id) override;
    void reportError(const core::Json& report) override;

    [[nodiscard]] static std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path);

  private:
#if TARGET_OS_OSX
    static constexpr std::string_view kName = "macos";
#elif TARGET_OS_TV
    static constexpr std::string_view kName = "tvos";
#else
    static constexpr std::string_view kName = "ios";
#endif

    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    [[nodiscard]] static bool isTreeWanted() noexcept;
    static void showTree(std::span<const AccessibilityElement> elements, std::uint64_t focused);
    static void announce(std::string_view text, bool interrupt);
    [[nodiscard]] static std::filesystem::path getContentStoreDirectory(std::string_view identifier);
};

} // namespace haylen::platform
