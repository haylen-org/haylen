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

#include "haylen/io/PackageReader.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/ScreenRequest.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/port/Services.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform {

// The services of the web runtime, which reach the page through the page side of `Module.haylenRuntime`: the platform, the screens the page knows, the screen of the page with its safe area, orientation and fold, the web parts of plugins, the mirror of the UI for screen readers and the video decoder of the browser. A page has no desktop, opens no process for a link, since it is the link that opened it, and reads no font of the system.
class WebServices final : public port::PlatformService, public port::DisplayService, public port::ScreenService {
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

    [[nodiscard]] static std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path);

  private:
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
    static void showTree(std::span<const AccessibilityElement> elements, std::uint64_t focused);
    static void announce(std::string_view text, bool interrupt);
};

} // namespace haylen::platform
