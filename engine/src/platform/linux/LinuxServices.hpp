#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/platform/native/HaylenNative.h"
#include "haylen/port/Services.hpp"

namespace haylen::platform {

// The services of Linux desktops: the platform, its displays, its windows among other windows, the links that start a new process of the app, the screen reader of AT-SPI and the fonts of fontconfig. Linux has no handler registry in the language of the platform, so native libraries and C++ plugins answer the methods of apps, and it gates none of the permissions of the engine for an app outside a sandbox.
class LinuxServices final : public port::PlatformService {
  public:
    [[nodiscard]] static port::Services create();
    void initialize() override;
    void shutdown() noexcept override;
    [[nodiscard]] std::shared_ptr<io::Package> openBundledPackage() override;

  private:
    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getContentStoreDirectory(std::string_view identifier);
    static void updateWindow();
    [[nodiscard]] static HaylenNativeWindow getNativeWindow();
};

} // namespace haylen::platform
