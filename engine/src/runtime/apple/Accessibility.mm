#import "runtime/apple/Accessibility.hpp"

#include <algorithm>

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

#if !TARGET_OS_OSX
id<UIFocusEnvironment> Accessibility::getPreferredFocus() const noexcept {
    return view.pinned != nil ? view : nil;
}
#endif

#if TARGET_OS_OSX
void Accessibility::attachOutput(std::uint32_t output, NSWindow* window, HaylenNativeViewsLayer* views) {
    HaylenAccessibilityView* attached = findOutput(output);
    if (attached != nil && attached.window == window) {
        return;
    }

    detachOutput(output);
    HaylenAccessibilityView* outputView = [[HaylenAccessibilityView alloc] initWithFrame:CGRectZero];
    outputView.output = YES;
    [outputView attachToView:window.contentView nativeViews:views];
    outputs.push_back({.output = output, .view = outputView});
}

void Accessibility::detachOutput(std::uint32_t output) {
    HaylenAccessibilityView* outputView = findOutput(output);
    if (outputView == nil) {
        return;
    }

    [outputView removeFromSuperview];
    std::erase_if(outputs, [output](const OutputView& kept) { return kept.output == output; });
}

bool Accessibility::isOutputWanted(std::uint32_t output) const noexcept {
    HaylenAccessibilityView* outputView = findOutput(output);
    return outputView != nil && outputView.wanted == YES;
}

void Accessibility::showOutput(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    [findOutput(output) updateElements:elements changes:changes];
}

HaylenAccessibilityView* Accessibility::findOutput(std::uint32_t output) const noexcept {
    const auto found = std::ranges::find(outputs, output, &OutputView::output);
    return found != outputs.end() ? found->view : nil;
}
#endif

} // namespace haylen::platform::apple
