#pragma once

#include <memory>
#include <string_view>

#import "runtime/apple/HaylenAccessibilityView.h"
#import "runtime/apple/HaylenNativeViewsLayer.h"

namespace haylen::platform::apple {

// The screen readers of Apple platforms, which read the elements of the UI from a view that lies over the view of the app once the window of the app exists.
class Accessibility final {
  public:
    // Lies over the view of the app, with the hosts of the native views inside the elements of their nodes.
#if TARGET_OS_OSX
    void attach(NSView* host, HaylenNativeViewsLayer* nativeViews);
#else
    void attach(UIView* host, HaylenNativeViewsLayer* nativeViews);
#endif

    [[nodiscard]] bool isTreeWanted() const noexcept;
    void showTree(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes);
    void announce(std::string_view text, bool interrupt);

  private:
    HaylenAccessibilityView* view = [[HaylenAccessibilityView alloc] initWithFrame:CGRectZero];
};

} // namespace haylen::platform::apple
