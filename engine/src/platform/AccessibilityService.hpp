#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string_view>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/AccessibilityProvider.hpp"
#include "platform/AccessibilityMirror.hpp"

namespace haylen::platform {

// Provides `haylen.platform.Accessibility` for a platform from the functions of its screen reader, such as the accessibility of UIKit or AT-SPI on Linux. It keeps the tree of the updates and hands the screen reader every element in its place on the screen, with the element that holds the focus.
class AccessibilityService final : public AccessibilityProvider {
  public:
    using Wanted = std::function<bool()>;
    using Show = std::function<void(std::span<const AccessibilityElement> elements, std::uint64_t focused)>;
    using Say = std::function<void(std::string_view text, bool interrupt)>;

    AccessibilityService(Wanted wanted, Show show, Say say);

    [[nodiscard]] bool isWanted() noexcept override;
    void update(const AccessibilityClient::Update& update) override;
    void announce(std::string_view text, AccessibilityClient::Live live) noexcept override;

  private:
    Wanted wantsTree;
    Show showTree;
    Say sayText;
    AccessibilityMirror mirror;
};

} // namespace haylen::platform
