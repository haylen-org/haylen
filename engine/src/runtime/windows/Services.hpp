#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "runtime/RuntimePlugin.hpp"

namespace haylen::platform::windows {

// The services of Windows: the platform, its displays, its windows among other windows, the handles of the window, its main thread and the messages of its queue, the links that start a new process of the app, UI Automation, the fonts of DirectWrite, the video decoder of Media Foundation and the headphones of the route of the audio output. Windows has no handler registry in the language of the platform, so native libraries and C++ plugins answer the methods of apps, and it gates none of the permissions of the engine for a desktop app.
class Services final {
  public:
    static void provide(RuntimePlugin& runtime);
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage();

    [[nodiscard]] static std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path);

  private:
    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getLocalData();
    [[nodiscard]] static std::filesystem::path getCacheDirectory(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getAppGroupFolder(std::string_view group);
    [[nodiscard]] static std::filesystem::path getContentStoreDirectory(std::string_view identifier);
    static void setWindowBackground(const math::Color& value);
};

} // namespace haylen::platform::windows
