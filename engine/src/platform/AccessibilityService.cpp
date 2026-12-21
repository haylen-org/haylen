#include "platform/AccessibilityService.hpp"

#include <utility>

namespace haylen::platform {

AccessibilityService::AccessibilityService(Wanted wanted, Show show, Say say, LiveRegions liveRegions) : wantsTree(std::move(wanted)), showTree(std::move(show)), sayText(std::move(say)), regions(liveRegions) {}

bool AccessibilityService::isWanted() noexcept {
    return wantsTree();
}

void AccessibilityService::update(const AccessibilityClient::Update& update) {
    const AccessibilityElements::Changes changes = elements->apply(update);
    showTree(elements, changes);
    if (regions == LiveRegions::Said) {
        sayTold(changes);
    }
}

// A live element says its label and its value, and an assertive one interrupts what the reader says.
void AccessibilityService::sayTold(const AccessibilityElements::Changes& changes) {
    for (const std::uint64_t id : changes.told) {
        const AccessibilityElement element = elements->find(id).value().element;
        told.assign(element.label);
        if (!element.label.empty() && !element.value.empty()) {
            told.append(", ");
        }

        told.append(element.value);
        if (!told.empty()) {
            sayText(told, element.live == AccessibilityElement::Live::Assertive);
        }
    }
}

// A text that the screen reader tells as a live region that is off is never said, as the description of the contract says.
void AccessibilityService::announce(std::string_view text, AccessibilityClient::Live live) noexcept {
    if (live == AccessibilityClient::Live::Off) {
        return;
    }

    sayText(text, live == AccessibilityClient::Live::Assertive);
}

} // namespace haylen::platform
