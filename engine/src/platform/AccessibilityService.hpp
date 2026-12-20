#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>

#include "haylen/platform/AccessibilityProvider.hpp"
#include "platform/AccessibilityElements.hpp"

namespace haylen::platform {

// Provides `haylen.platform.Accessibility` for a platform from the functions of its screen reader, such as the accessibility of UIKit or AT-SPI on Linux. It keeps the elements of the updates and hands the screen reader what each update changed, which the screen reader reads from the elements, each in its place on the screen.
class AccessibilityService final : public AccessibilityProvider {
  public:
    using Wanted = std::function<bool()>;
    using Show = std::function<void(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes)>;
    using Say = std::function<void(std::string_view text, bool interrupt)>;

    AccessibilityService(Wanted wanted, Show show, Say say);

    [[nodiscard]] bool isWanted() noexcept override;
    void update(const AccessibilityClient::Update& update) override;
    void announce(std::string_view text, AccessibilityClient::Live live) noexcept override;

  private:
    Wanted wantsTree;
    Show showTree;
    Say sayText;
    std::shared_ptr<AccessibilityElements> elements = std::make_shared<AccessibilityElements>();
};

} // namespace haylen::platform
