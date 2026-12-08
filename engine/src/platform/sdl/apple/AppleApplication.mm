#import "platform/sdl/apple/AppleApplication.hpp"

#include "platform/NativeWindow.hpp"
#include "platform/sdl/Runtime.hpp"

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>

#import "platform/apple/AppleScroll.hpp"
#import "platform/apple/HaylenFieldEditor.h"
#import "platform/sdl/apple/HaylenAppDelegate.h"
#else
#import <UIKit/UIKit.h>
#include <objc/runtime.h>

#include <SDL3/SDL_hints.h>

#import "platform/apple/AppleGamepads.hpp"
#import "platform/apple/AppleOrientation.hpp"
#import "platform/apple/AppleSplash.hpp"
#import "platform/apple/AppleTheme.hpp"
#import "platform/apple/HaylenAccessibilityView.h"
#import "platform/apple/HaylenOverlayLayer.h"
#import "platform/apple/HaylenScrollGesture.h"
#import "platform/sdl/apple/HaylenRootViewController.h"
#import "platform/sdl/apple/HaylenSceneDelegate.h"
#endif

namespace haylen::platform::sdl {

#if TARGET_OS_OSX
// The application keeps its delegate for the whole process, since AppKit holds it only weakly.
void AppleApplication::prepare() {
    static HaylenAppDelegate* delegate = [HaylenAppDelegate new];
    [NSApplication sharedApplication];
    NSApp.activationPolicy = NSApplicationActivationPolicyRegular;
    NSApp.delegate = delegate;
}

// The scrolls of the window reach the app in the order of the events that SDL reads, with the phases of the trackpad that SDL leaves out.
void AppleApplication::finishLaunching(Runtime& runtime) {
    [NSApp finishLaunching];
    AppleScroll::watch([&runtime](const Event& event) { runtime.post(event); });
}

void AppleApplication::prepareWindow(const core::AppConfig&) {}

bool AppleApplication::isTextFieldFocused() noexcept {
    NSWindow* window = (__bridge NSWindow*)NativeWindow::getHandle();
    return [window.firstResponder isKindOfClass:HaylenFieldEditor.class];
}
#else
// SDL names the class that UIKit creates as the delegate of the application through a class method of its own delegate, which names the delegate of Haylen instead. SDL takes every orientation, so it never turns the size of the window it opens, and once the window opened its view controller and the application delegate answer UIKit with the orientations of `haylen.json` or of the lock of the app.
void AppleApplication::prepare() {
    const IMP name = imp_implementationWithBlock(^NSString*(id) { return NSStringFromClass(HaylenSceneDelegate.class); });
    class_replaceMethod(object_getClass(HaylenSceneDelegate.superclass), @selector(getSceneDelegateClassName), name, "@@:");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown");
}

void AppleApplication::prepareWindow([[maybe_unused]] const core::AppConfig& config) {
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    AppleOrientation::prepare(config.orientation);
#endif
}

// The view of the app holds the overlay of the plugins and the elements of screen readers, and above them the launch screen until the splash ends, reads the scrolls of a pointer and, outside tvOS, hands the buttons of controllers to GameController alone. The view controller of SDL answers UIKit with the status bar and the orientations of the app, and the plugins hear the scene connect once the window of the app is in it.
void AppleApplication::finishLaunching([[maybe_unused]] Runtime& runtime) {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
#if (TARGET_OS_IOS && !TARGET_OS_MACCATALYST) || TARGET_OS_VISION
    object_setClass(window.rootViewController, HaylenRootViewController.class);
#endif
    UIView* content = window.rootViewController.view;
    [HaylenAccessibilityView.shared attachToView:content];
    [HaylenOverlayLayer.shared attachToView:content];
    AppleSplash::cover(window.rootViewController);
    AppleTheme::observe(window);
#if !TARGET_OS_TV
    HaylenScrollGesture* scrolls = [[HaylenScrollGesture alloc] initWithDelivery:[&runtime](const Event& event) { runtime.post(event); }];
    [content addGestureRecognizer:scrolls];
    AppleGamepads::claim(content);
#endif
    [static_cast<HaylenSceneDelegate*>(window.windowScene.delegate) connectPlugins];
}

void AppleApplication::checkSurface(SurfaceCheck& check) {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    UIView* view = window.rootViewController.view;
    CALayer* layer = view.layer;
    // The layer of the view is the Metal layer that SDL made, which the platform layer reads through key-value coding, since only the GPU devices see the headers of their graphics APIs.
    if (![layer respondsToSelector:@selector(drawableSize)]) {
        return;
    }

    const CGSize windowSize = window.bounds.size;
    const CGSize viewSize = view.bounds.size;
    const CGSize drawable = [[layer valueForKey:@"drawableSize"] CGSizeValue];
    check.check({
        .window = {static_cast<float>(windowSize.width), static_cast<float>(windowSize.height)},
        .view = {static_cast<float>(viewSize.width), static_cast<float>(viewSize.height)},
        .scale = static_cast<float>(layer.contentsScale),
        .drawable = {static_cast<float>(drawable.width), static_cast<float>(drawable.height)},
    });
}
#endif

} // namespace haylen::platform::sdl
