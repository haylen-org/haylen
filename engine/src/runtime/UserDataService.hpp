#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

#include "haylen/platform/UserDataProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.UserData` for a platform from its functions, such as those that find the application support folder of Apple platforms or the database of a browser. It keeps the texts it answers until the next call.
class UserDataService final : public UserDataProvider {
  public:
    // The folder of the user data of an app and, where the platform keeps caches, the folder of its caches, the commit of a platform that does not save every write at once, and the sentence of a platform whose apps may not reach their user data.
    struct Functions {
        std::function<std::filesystem::path(std::string_view identifier)> directory{};
        std::function<std::filesystem::path(std::string_view identifier)> cacheDirectory{};
        std::function<void()> persist{};
        std::function<std::string()> refusal{};
    };

    explicit UserDataService(Functions value);

    [[nodiscard]] std::string_view getDirectory(std::string_view identifier) override;
    [[nodiscard]] std::string_view getCacheDirectory(std::string_view identifier) override;
    void persist() override;
    [[nodiscard]] std::string_view getRefusal() override;

  private:
    static void assign(std::string& text, const std::filesystem::path& path);

    Functions functions;
    std::string directory;
    std::string cacheDirectory;
    std::string refusal;
};

} // namespace haylen::platform
