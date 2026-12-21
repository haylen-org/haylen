#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/platform/NetworkProvider.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The network of an app on Android, the only platform where the project of an app declares network access, through the permission `INTERNET` of its manifest.
class Network final : public NetworkProvider {
  public:
    explicit Network(std::shared_ptr<Jni> value);

    [[nodiscard]] std::string_view getRequirement() noexcept override;

    // Whether Android lets the app reach the local network now, from any thread and without a prompt, for the failures that explain why it blocked a request, which an app that targets Android 17 reaches only with the permission `ACCESS_LOCAL_NETWORK`. A call that Java failed counts as allowed, so a failure explains nothing it cannot tell.
    [[nodiscard]] bool isLocalNetworkAllowed();

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method requirementMethod;
    Jni::Method localNetworkAllowedMethod;

    // The manifest of the app stays the same while the process runs, so the activity reports the requirement once.
    std::optional<std::string> requirement;
};

} // namespace haylen::platform::android
