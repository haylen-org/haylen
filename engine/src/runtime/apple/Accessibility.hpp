#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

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

#if !TARGET_OS_OSX
    // The view of the elements while one of them holds the focus of the GUI, which the root of the window prefers for the focus of UIKit, and nil otherwise.
    [[nodiscard]] id<UIFocusEnvironment> getPreferredFocus() const noexcept;
#endif

#if TARGET_OS_OSX
    // Lies over the content of the window of an output with a view of its own, which holds the elements of the GUIs on the output until the window goes, with the native views of that window inside the elements of their nodes, and keeps the view while the output keeps its window.
    void attachOutput(std::uint32_t output, NSWindow* window, HaylenNativeViewsLayer* views);
    void detachOutput(std::uint32_t output);

    // Whether an assistive technology asked the view of an output for its elements or VoiceOver runs, and nothing is wanted of an output without a window.
    [[nodiscard]] bool isOutputWanted(std::uint32_t output) const noexcept;
    void showOutput(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes);
#endif

  private:
#if TARGET_OS_OSX
    struct OutputView {
        std::uint32_t output = 0;
        HaylenAccessibilityView* view = nil;
    };

    [[nodiscard]] HaylenAccessibilityView* findOutput(std::uint32_t output) const noexcept;

    std::vector<OutputView> outputs;
#endif
    HaylenAccessibilityView* view = [[HaylenAccessibilityView alloc] initWithFrame:CGRectZero];
};

} // namespace haylen::platform::apple
