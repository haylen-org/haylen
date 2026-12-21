#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

#include "haylen/platform/UserDataProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.UserData` for a platform from the functions that find, commit and refuse the folders of the user data of apps, such as the application support folder of Apple platforms or the database of a browser, where a platform that saves every write at once passes no function to persist and a platform whose apps always reach their user data passes no function to refuse. It keeps the texts it answers until the next call.
class UserDataService final : public UserDataProvider {
  public:
    using Find = std::function<std::filesystem::path(std::string_view identifier)>;
    using Persist = std::function<void()>;
    using Refuse = std::function<std::string()>;

    UserDataService(Find find, Persist persist, Refuse refuse);

    [[nodiscard]] std::string_view getDirectory(std::string_view identifier) override;
    void persist() override;
    [[nodiscard]] std::string_view getRefusal() override;

  private:
    Find findDirectory;
    Persist persistData;
    Refuse readRefusal;
    std::string directory;
    std::string refusal;
};

} // namespace haylen::platform
