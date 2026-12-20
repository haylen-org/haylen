#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "haylen/platform/NetworkProvider.hpp"

namespace haylen::platform {

// The network of an app on Android, the only platform where the project of an app declares network access, through the permission `INTERNET` of its manifest.
class AndroidNetwork final : public NetworkProvider {
  public:
    [[nodiscard]] std::string_view getRequirement() noexcept override;

  private:
    // The manifest of the app stays the same while the process runs, so the activity reports the requirement once.
    std::optional<std::string> requirement;
};

} // namespace haylen::platform
