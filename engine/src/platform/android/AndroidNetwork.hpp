#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/platform/NetworkProvider.hpp"
#include "platform/android/AndroidJni.hpp"

namespace haylen::platform {

// The network of an app on Android, the only platform where the project of an app declares network access, through the permission `INTERNET` of its manifest.
class AndroidNetwork final : public NetworkProvider {
  public:
    explicit AndroidNetwork(std::shared_ptr<AndroidJni> value);

    [[nodiscard]] std::string_view getRequirement() noexcept override;

    // Whether Android lets the app reach the local network now, from any thread and without a prompt, for the failures that explain why it blocked a request, which an app that targets Android 17 reaches only with the permission `ACCESS_LOCAL_NETWORK`. A call that Java failed counts as allowed, so a failure explains nothing it cannot tell.
    [[nodiscard]] bool isLocalNetworkAllowed();

  private:
    std::shared_ptr<AndroidJni> jni;
    AndroidJni::Method requirementMethod;
    AndroidJni::Method localNetworkAllowedMethod;

    // The manifest of the app stays the same while the process runs, so the activity reports the requirement once.
    std::optional<std::string> requirement;
};

} // namespace haylen::platform
