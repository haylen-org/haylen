#pragma once

#include <string>
#include <string_view>

#include "haylen/platform/UserDataProvider.hpp"

namespace haylen::platform {

// The user data of the test port, which keeps the files of each app in a folder of the machine that builds it, where every write is saved and nothing keeps the apps from their files.
class TestPortUserData final : public UserDataProvider {
  public:
    [[nodiscard]] std::string_view getDirectory(std::string_view identifier) override;
    void persist() override;
    [[nodiscard]] std::string_view getRefusal() noexcept override;

  private:
    std::string directory;
};

} // namespace haylen::platform
