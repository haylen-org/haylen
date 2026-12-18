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

#include "haylen/gpu/Surface.hpp"
#include "haylen/input/GamepadMotion.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/port/Services.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "platform/OutputReport.hpp"

namespace haylen::platform {

// The services of Android, which reach the activity through JNI: the platform, its displays, the screen of the activity with its insets, orientation, bars, gestures, fold and cutouts, the Android parts of plugins, why it blocked a connection, the accessibility tree, the controllers, the outputs of the app in presentations on other displays, the video decoder of the media codecs and the fonts of the font matcher. The activity fills its display and hands the links that open the app to the activity that runs.
class AndroidServices final : public port::PlatformService {
  public:
    [[nodiscard]] static port::Services create();
    void initialize() override;
    void shutdown() noexcept override;
    [[nodiscard]] std::shared_ptr<io::Package> openBundledPackage() override;

    [[nodiscard]] static std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path);

  private:
    [[nodiscard]] static math::Insets getSafeAreaInsets();
    [[nodiscard]] static Orientation getOrientation();
    static void lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback);
    static void setStatusBar(Window::StatusBar value);
    [[nodiscard]] static float getStatusBarHeight();
    static void setSystemGestures(Window::SystemGestures value);
    [[nodiscard]] static std::optional<Fold> getFold();
    static void getCutouts(std::vector<math::Rect>& cutouts);
    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    [[nodiscard]] static SystemInfo getSystemInfo();
    [[nodiscard]] static math::Rect getWindowFrame();
    [[nodiscard]] static bool isTreeWanted() noexcept;
    static void showTree(std::span<const AccessibilityElement> elements, std::uint64_t focused);
    static void announce(std::string_view text, bool interrupt);
    [[nodiscard]] static std::filesystem::path getContentStoreDirectory(std::string_view identifier);
    static void writeClipboard(std::string_view text, const std::function<void(SystemAnswer answer)>& callback);
    static void readClipboard(const std::function<void(SystemAnswer answer, std::string text)>& callback);
    static void setGamepadMotion(input::GamepadMotion::Sensors sensors);
    [[nodiscard]] static std::string openOutput(std::uint32_t number, std::string_view display, const Output::Options& options);
    [[nodiscard]] static OutputReport getOutputReport(std::uint32_t number);
    [[nodiscard]] static gpu::Surface prepareOutput(std::uint32_t number, const gpu::Surface& native);
};

} // namespace haylen::platform
