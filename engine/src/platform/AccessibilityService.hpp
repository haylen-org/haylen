#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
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

    // Whether the screen reader tells the changes of live elements itself, or the service says them as announcements on a platform without live regions.
    enum class LiveRegions : std::uint8_t {
        Platform,
        Said,
    };

    AccessibilityService(Wanted wanted, Show show, Say say, LiveRegions liveRegions);

    [[nodiscard]] bool isWanted() noexcept override;
    void update(const AccessibilityClient::Update& update) override;
    void announce(std::string_view text, AccessibilityClient::Live live) noexcept override;

  private:
    void sayTold(const AccessibilityElements::Changes& changes);

    Wanted wantsTree;
    Show showTree;
    Say sayText;
    LiveRegions regions;
    std::string told;
    std::shared_ptr<AccessibilityElements> elements = std::make_shared<AccessibilityElements>();
};

} // namespace haylen::platform
