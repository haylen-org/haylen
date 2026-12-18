#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/native/HaylenNative.h"
#include "haylen/port/Services.hpp"
#include "platform/NativeVideoDecoder.hpp"

namespace haylen::platform {

// The services of Windows: the platform, its displays, its windows among other windows, the links that start a new process of the app, UI Automation, the fonts of DirectWrite and the video decoder of Media Foundation. Windows has no handler registry in the language of the platform, so native libraries and C++ plugins answer the methods of apps, and it gates none of the permissions of the engine for a desktop app.
class WindowsServices final : public port::PlatformService {
  public:
    [[nodiscard]] static port::Services create();
    void initialize() override;
    void shutdown() noexcept override;
    [[nodiscard]] std::shared_ptr<io::Package> openBundledPackage() override;

    [[nodiscard]] static std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path);

  private:
    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getContentStoreDirectory(std::string_view identifier);
    static void setWindowBackground(const math::Color& value);
    static void watchWindow();
    [[nodiscard]] static HaylenNativeWindow getNativeWindow();
};

} // namespace haylen::platform
