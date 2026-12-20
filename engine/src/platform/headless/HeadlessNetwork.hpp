#pragma once

#include <string>
#include <string_view>

#include "haylen/platform/NetworkProvider.hpp"

namespace haylen::platform {

// The network of the headless runtime, which reports the requirement that its device keeps, empty unless a test sets one, the way a platform reports what the project of the app lacks for network access.
class HeadlessNetwork final : public NetworkProvider {
  public:
    explicit HeadlessNetwork(const std::string& value) noexcept : requirement(value) {}

    [[nodiscard]] std::string_view getRequirement() noexcept override {
        return requirement;
    }

  private:
    const std::string& requirement;
};

} // namespace haylen::platform
