#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#import <UIKit/UIKit.h>

#include "haylen/platform/Window.hpp"

namespace haylen::platform::apple {

// The status bar of an iPhone or iPad, which `HaylenRootViewController` shows as the app asks. Until the app sets it, the status bar stays as the Info.plist launched it from `haylen.json`.
class StatusBar final {
  public:
    [[nodiscard]] Window::StatusBar get() const noexcept {
        return current;
    }
    void set(Window::StatusBar value);
    [[nodiscard]] UIStatusBarStyle getStyle() const noexcept;

    // The height in framebuffer pixels of the status bar that shows, which UIKit also hides in landscape on an iPhone.
    [[nodiscard]] static float getHeight();

  private:
    [[nodiscard]] static Window::StatusBar fromInfoPlist();

    Window::StatusBar current = fromInfoPlist();
};

} // namespace haylen::platform::apple
#endif
