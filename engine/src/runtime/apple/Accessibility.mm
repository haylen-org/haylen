#import "runtime/apple/Accessibility.hpp"

#import "runtime/apple/Strings.hpp"

namespace haylen::platform::apple {

#if TARGET_OS_OSX
void Accessibility::attach(NSView* host, HaylenNativeViewsLayer* nativeViews) {
#else
void Accessibility::attach(UIView* host, HaylenNativeViewsLayer* nativeViews) {
#endif
    [view attachToView:host nativeViews:nativeViews];
}

bool Accessibility::isTreeWanted() const noexcept {
    return view.wanted == YES;
}

void Accessibility::showTree(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    [view updateElements:elements changes:changes];
}

void Accessibility::announce(std::string_view text, bool interrupt) {
    [view announce:Strings::toNSString(text) interrupt:interrupt ? YES : NO];
}

} // namespace haylen::platform::apple
