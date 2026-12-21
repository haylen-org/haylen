#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/io/Package.hpp"
#include "haylen/platform/native/HaylenNative.h"
#include "platform/RuntimePlugin.hpp"

namespace haylen::platform {

class LinuxAccessibility;

// The services of Linux desktops: the platform, its displays, its windows among other windows, the links that start a new process of the app, the screen reader of AT-SPI and the fonts of fontconfig. Linux has no handler registry in the language of the platform, so native libraries and C++ plugins answer the methods of apps, and it gates none of the permissions of the engine for an app outside a sandbox.
class LinuxServices final {
  public:
    // Provides the services on the plugin of the runtime, with the screen reader of AT-SPI that the entry also hands the window, which tells it the focus of the desktop.
    static void provide(RuntimePlugin& runtime, const std::shared_ptr<LinuxAccessibility>& accessibility);
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage();

  private:
    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getContentStoreDirectory(std::string_view identifier);
    static void updateWindow();
    [[nodiscard]] static HaylenNativeWindow getNativeWindow();
};

} // namespace haylen::platform
