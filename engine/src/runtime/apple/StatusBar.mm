#import "runtime/apple/StatusBar.hpp"

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#include "runtime/NativeWindow.hpp"

namespace haylen::platform::apple {

void StatusBar::set(Window::StatusBar value) {
    current = value;
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    [window.rootViewController setNeedsStatusBarAppearanceUpdate];
}

UIStatusBarStyle StatusBar::getStyle() const noexcept {
    switch (current) {
    case Window::StatusBar::Light:
        return UIStatusBarStyleLightContent;
    case Window::StatusBar::Dark:
        return UIStatusBarStyleDarkContent;
    case Window::StatusBar::Hidden:
    case Window::StatusBar::Auto:
        return UIStatusBarStyleDefault;
    }

    return UIStatusBarStyleDefault;
}

float StatusBar::getHeight() {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    UIStatusBarManager* manager = window.windowScene.statusBarManager;
    if (manager == nil || manager.isStatusBarHidden) {
        return 0.0F;
    }

    return static_cast<float>(manager.statusBarFrame.size.height) * NativeWindow::getScale();
}

// The keys that the Apple backend writes into the `Info.plist` from `haylen.json` launch the app with its status bar, so the view controller keeps it until the engine applies the same value.
Window::StatusBar StatusBar::fromInfoPlist() {
    NSDictionary* info = NSBundle.mainBundle.infoDictionary;
    if ([info[@"UIStatusBarHidden"] boolValue]) {
        return Window::StatusBar::Hidden;
    }

    NSString* style = info[@"UIStatusBarStyle"];
    if ([style isEqualToString:@"UIStatusBarStyleLightContent"]) {
        return Window::StatusBar::Light;
    }

    if ([style isEqualToString:@"UIStatusBarStyleDarkContent"]) {
        return Window::StatusBar::Dark;
    }

    return Window::StatusBar::Auto;
}

} // namespace haylen::platform::apple
#endif
