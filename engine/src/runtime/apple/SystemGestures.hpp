#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#import <UIKit/UIKit.h>

#include "haylen/platform/Window.hpp"

namespace haylen::platform::apple {

// The system gestures at the edges of an iPhone or iPad, which `HaylenRootViewController` hands UIKit as the app asks. Until the engine applies the value of `haylen.json`, the edges defer the gestures, which is the default of `haylen.json` too.
class SystemGestures final {
  public:
    void set(Window::SystemGestures value);
    [[nodiscard]] bool isHomeIndicatorAutoHidden() const noexcept;
    [[nodiscard]] UIRectEdge getDeferredEdges() const noexcept;

  private:
    Window::SystemGestures current = Window::SystemGestures::System;
};

} // namespace haylen::platform::apple
#endif
