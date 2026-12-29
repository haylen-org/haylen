#import "runtime/apple/Displays.hpp"

#if !TARGET_OS_OSX
#include <algorithm>
#include <utility>

#include "haylen/platform/Event.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"

namespace haylen::platform::apple {

#if TARGET_OS_VISION
std::vector<Display> Displays::getDisplays() {
    std::optional<Display> window = describeWindowDisplay();
    return window ? std::vector<Display>{std::move(*window)} : std::vector<Display>();
}

std::string Displays::getWindowDisplayId() {
    return "main";
}

// The window of the app is its display, in its own points, with the safe area of the window as the work area. visionOS tells no rate and no modes of what shows the window.
std::optional<Display> Displays::describeWindowDisplay() {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    if (window == nil) {
        return std::nullopt;
    }

    const CGRect bounds = window.bounds;
    const CGRect work = UIEdgeInsetsInsetRect(bounds, window.safeAreaInsets);
    const auto scale = static_cast<float>(window.traitCollection.displayScale);
    return Display{.id = "main", .bounds = {0.0F, 0.0F, static_cast<float>(bounds.size.width), static_cast<float>(bounds.size.height)}, .workArea = {static_cast<float>(work.origin.x), static_cast<float>(work.origin.y), static_cast<float>(work.size.width), static_cast<float>(work.size.height)}, .pixelDensity = scale, .primary = true};
}
#else
NSString* Displays::getId(UIScreen* screen) {
    if (screen == UIScreen.mainScreen) {
        return @"main";
    }

    NSString* known = [ids objectForKey:screen];
    if (known == nil) {
        known = [NSString stringWithFormat:@"screen-%lu", static_cast<unsigned long>(++counted)];
        [ids setObject:known forKey:screen];
    }

    return known;
}

// The work area of the screen that shows the window of the app leaves out the safe area of the window, and the one of another screen the edges that a TV may crop, which UIKit compensates for. UIKit gives screens no names, and each mode of a screen is a size of its pixels at the rate that the screen shows.
Display Displays::describe(UIScreen* screen) {
    const CGRect bounds = screen.bounds;
    UIEdgeInsets insets = UIEdgeInsetsZero;
#if !TARGET_OS_TV
    insets = screen.overscanCompensationInsets;
#endif
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    if (window != nil && window.windowScene.screen == screen) {
        insets = window.safeAreaInsets;
    }

    const CGRect work = UIEdgeInsetsInsetRect(bounds, insets);
    const auto rate = static_cast<float>(screen.maximumFramesPerSecond);
    const auto scale = static_cast<float>(screen.scale);
    std::vector<Display::Mode> modes;
#if !TARGET_OS_TV
    for (UIScreenMode* mode in screen.availableModes) {
        const Display::Mode found{.width = static_cast<int>(mode.size.width), .height = static_cast<int>(mode.size.height), .refreshRate = rate, .pixelDensity = scale};
        if (std::ranges::find(modes, found) == modes.end()) {
            modes.push_back(found);
        }
    }
#endif
    return {.id = getId(screen).UTF8String, .bounds = {0.0F, 0.0F, static_cast<float>(bounds.size.width), static_cast<float>(bounds.size.height)}, .workArea = {static_cast<float>(work.origin.x), static_cast<float>(work.origin.y), static_cast<float>(work.size.width), static_cast<float>(work.size.height)}, .pixelDensity = scale, .refreshRate = rate, .headroom = getHeadroom(screen), .primary = screen == UIScreen.mainScreen, .modes = std::move(modes)};
}

float Displays::getHeadroom(UIScreen* screen) {
    if (@available(iOS 16.0, tvOS 16.0, *)) {
        return static_cast<float>(screen.currentEDRHeadroom);
    }

    return 1.0F;
}

std::vector<Display> Displays::getDisplays() {
    NSMutableArray<UIScreen*>* screens = [NSMutableArray arrayWithObject:UIScreen.mainScreen];
    for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
        if ([scene isKindOfClass:UIWindowScene.class] && ![screens containsObject:static_cast<UIWindowScene*>(scene).screen]) {
            [screens addObject:static_cast<UIWindowScene*>(scene).screen];
        }
    }

    std::vector<Display> displays;
    displays.reserve(screens.count);
    for (UIScreen* screen in screens) {
        displays.push_back(describe(screen));
    }

    return displays;
}

std::string Displays::getWindowDisplayId() {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    UIScreen* screen = window.windowScene.screen;
    return getId(screen != nil ? screen : UIScreen.mainScreen).UTF8String;
}

std::optional<Display> Displays::describeWindowDisplay() {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    UIScreen* screen = window.windowScene.screen;
    if (screen == nil) {
        return std::nullopt;
    }

    return describe(screen);
}

void Displays::followHeadroom() {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    UIScreen* screen = window.windowScene.screen;
    if (screen == nil) {
        return;
    }

    const float headroom = getHeadroom(screen);
    if (headroom != windowDisplay.headroom) {
        windowDisplay.headroom = headroom;
        changed();
    }
}
#endif

// UIKit reports no change of what shows the window, so every layout of the window compares the display of the window with the one before.
// A scene often opens upright and turns to the orientation of the app right after, and UIKit reports no change of the screen when it turns.
void Displays::followWindow() {
    std::optional<Display> shown = describeWindowDisplay();
    if (!shown || *shown == windowDisplay) {
        return;
    }

    windowDisplay = std::move(*shown);
    changed();
}

void Displays::changed() {
    Player::postEvent({.type = Event::Type::DisplaysChanged});
}

} // namespace haylen::platform::apple
#endif
