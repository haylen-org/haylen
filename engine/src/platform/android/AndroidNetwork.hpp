#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/platform/NetworkProvider.hpp"

namespace haylen::platform {

// The network of an app on Android, the only platform where the project of an app declares network access, through the permission `INTERNET` of its manifest, and whose Local Network Protection drops the connections of an app that may not reach the local network.
class AndroidNetwork final : public NetworkProvider {
  public:
    [[nodiscard]] std::string_view explainBlockedSocket(std::int64_t socket) noexcept override;
    [[nodiscard]] std::string_view getRequirement() noexcept override;

  private:
    static constexpr std::string_view kLocalNetworkBlocked = "Android blocked the connection, because the app may not reach the local network without the permission \"android.permission.ACCESS_LOCAL_NETWORK\", which a plugin of the app declares in the manifest and asks the person for.";

    // The manifest of the app stays the same while the process runs, so the activity reports the requirement once.
    std::optional<std::string> requirement;
};

} // namespace haylen::platform
