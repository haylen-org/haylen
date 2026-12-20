#include "platform/AccessibilityService.hpp"

#include <utility>

namespace haylen::platform {

AccessibilityService::AccessibilityService(Wanted wanted, Show show, Say say) : wantsTree(std::move(wanted)), showTree(std::move(show)), sayText(std::move(say)) {}

bool AccessibilityService::isWanted() noexcept {
    return wantsTree();
}

void AccessibilityService::update(const AccessibilityClient::Update& update) {
    const AccessibilityElements::Changes changes = elements->apply(update);
    showTree(elements, changes);
}

// A text that the screen reader tells as a live region that is off is never said, as the description of the contract says.
void AccessibilityService::announce(std::string_view text, AccessibilityClient::Live live) noexcept {
    if (live == AccessibilityClient::Live::Off) {
        return;
    }

    sayText(text, live == AccessibilityClient::Live::Assertive);
}

} // namespace haylen::platform
