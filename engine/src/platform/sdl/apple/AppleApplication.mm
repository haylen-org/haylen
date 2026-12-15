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

#include <utility>

#include <SDL3/SDL_hints.h>

#include "haylen/core/EngineHolds.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Player.hpp"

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
// A hold of the engine that a plugin makes before any scene of the window connected, such as in the scene of the car display of CarPlay, starts the app.
void AppleApplication::prepare() {
    const IMP name = imp_implementationWithBlock(^NSString*(id) { return NSStringFromClass(HaylenSceneDelegate.class); });
    class_replaceMethod(object_getClass(HaylenSceneDelegate.superclass), @selector(getSceneDelegateClassName), name, "@@:");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown");
    Player::getKernel().getEngineHolds().setWake(&AppleApplication::wake);
}

bool AppleApplication::takeStart() noexcept {
    return !std::exchange(started, true);
}

// A hold on the main thread starts the app at once, so the scene that holds it can add its display to the app that runs, and a hold on another thread starts it at the next turn of the main run loop.
void AppleApplication::wake() {
    if (NSThread.isMainThread) {
        startForHold();
        return;
    }

    // clang-format off
    dispatch_async(dispatch_get_main_queue(), ^{
      BoundaryGuard::run("the start of the app for a hold of the engine", [] { startForHold(); });
    });
    // clang-format on
}

// SDL runs the app from the resources of the bundle, as it does when the scene of the window connects.
void AppleApplication::startForHold() {
    if (!takeStart()) {
        return;
    }

    [NSFileManager.defaultManager changeCurrentDirectoryPath:NSBundle.mainBundle.resourcePath];
    Runtime::enterForHold();
}

void AppleApplication::prepareWindow([[maybe_unused]] const core::AppConfig& config) {
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    AppleOrientation::prepare(config.orientation);
#endif
}

// The view of the app holds the overlay of the plugins and the elements of screen readers, and above them the launch screen until the splash ends, reads the scrolls of a pointer and, outside tvOS, hands the buttons of controllers to GameController alone. The view controller of SDL answers UIKit with the status bar and the orientations of the app, and the plugins hear the scene connect once the window of the app is in it.
void AppleApplication::finishLaunching([[maybe_unused]] Runtime& runtime) {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    // A window that SDL opened for a hold of the engine lies in no scene, or in a scene that SDL found and that does not hold the window of the app, such as one of an external display, which it leaves.
    if (![window.windowScene.delegate isKindOfClass:HaylenSceneDelegate.class]) {
        window.windowScene = nil;
    }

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
    [HaylenSceneDelegate placeWindow:window];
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
