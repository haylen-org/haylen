#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/io/Package.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "runtime/RuntimePlugin.hpp"

namespace haylen::platform::sdl::linux {}

namespace haylen::platform {
class Desktop;
}

namespace haylen::platform::linux {

class Accessibility;

// The services of Linux desktops: the platform, its displays, its windows among other windows, the links that start a new process of the app, the screen reader of AT-SPI, the fonts of fontconfig and the route of the audio output of PulseAudio. Linux has no handler registry in the language of the platform, so native libraries and C++ plugins answer the methods of apps, and it gates none of the permissions of the engine for an app outside a sandbox.
class Services final {
  public:
    // Provides the services on the plugin of the runtime, with the screen reader of AT-SPI and the desktop window that the entry also hands the window, which tells the screen reader the focus of the desktop and releases the desktop with the window.
    static void provide(RuntimePlugin& runtime, const std::shared_ptr<Accessibility>& accessibility, const std::shared_ptr<platform::sdl::linux::Desktop>& desktop);
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage();

  private:
    [[nodiscard]] static std::filesystem::path getDataHome();
    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getCacheDirectory(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getAppGroupFolder(std::string_view group);
    [[nodiscard]] static std::filesystem::path getContentStoreDirectory(std::string_view identifier);
};

} // namespace haylen::platform::linux
