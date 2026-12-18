#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/platform/NetworkProvider.hpp"

namespace haylen::platform {

// The network of the headless runtime, which blocks no connection and reports the requirement that a test sets, the way a platform reports what the project of the app lacks for network access.
class HeadlessNetwork final : public NetworkProvider {
  public:
    [[nodiscard]] std::string_view explainBlockedSocket(std::int64_t) noexcept override {
        return {};
    }

    [[nodiscard]] std::string_view getRequirement() noexcept override {
        return requirement;
    }

    void setRequirement(std::string value) noexcept {
        requirement = std::move(value);
    }

  private:
    std::string requirement;
};

} // namespace haylen::platform
