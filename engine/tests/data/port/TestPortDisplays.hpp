#pragma once

#include <string_view>

#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/SystemDisplaysProvider.hpp"

namespace haylen::platform {

// The one screen of the test port, which the window fills.
class TestPortDisplays final : public SystemDisplaysProvider {
  public:
    [[nodiscard]] SystemDisplaysClient::List getDisplays() override;
    [[nodiscard]] std::string_view getWindowDisplayId() override;
    [[nodiscard]] bool hasUnlistedDisplays() noexcept override;
    void requestEveryScreen(HaylenCallback answer) override;
    [[nodiscard]] math::Rect2D getWindowFrame() override;

  private:
    static constexpr std::string_view kId = "test-port";

    HaylenPlatformSystemDisplaysDisplay screen{};
};

} // namespace haylen::platform
