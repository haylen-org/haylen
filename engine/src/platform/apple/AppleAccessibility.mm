#import "platform/apple/AppleAccessibility.hpp"

#import "platform/apple/AppleStrings.hpp"

namespace haylen::platform {

#if TARGET_OS_OSX
void AppleAccessibility::attach(NSView* host) {
#else
void AppleAccessibility::attach(UIView* host) {
#endif
    [view attachToView:host];
}

bool AppleAccessibility::isTreeWanted() const noexcept {
    return view.wanted == YES;
}

void AppleAccessibility::showTree(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    [view updateElements:elements changes:changes];
}

void AppleAccessibility::announce(std::string_view text, bool interrupt) {
    [view announce:AppleStrings::toNSString(text) interrupt:interrupt ? YES : NO];
}

} // namespace haylen::platform
