#pragma once

#include <string_view>

#include "haylen/platform/SystemProvider.hpp"

namespace haylen::platform {

// What the test port is, which answers like a console on a TV: a controller instead of a mouse or a touch screen, and no keyboard.
class TestPortSystem final : public SystemProvider {
  public:
    [[nodiscard]] std::string_view getName() noexcept override;
    [[nodiscard]] SystemClient::Info getInfo() override;
    [[nodiscard]] bool hasPointerDevice() noexcept override;
    [[nodiscard]] bool hasKeyRepeats() noexcept override;
    [[nodiscard]] bool hasEdgeBack() noexcept override;
};

} // namespace haylen::platform
