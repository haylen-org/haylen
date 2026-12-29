#import "runtime/sdl/apple/Application.hpp"

#include <memory>
#include <utility>

#include "gpu/metal/WindowLayer.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/sdl/KnownGamepads.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/sdl/apple/FramePacer.hpp"

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>

#import "runtime/apple/HaylenFieldEditor.h"
#import "runtime/apple/Scroll.hpp"
#else
#import <UIKit/UIKit.h>
#include <objc/runtime.h>

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_system.h>

#include "haylen/core/EngineHolds.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"

#import "runtime/apple/BackgroundTaskFrames.hpp"
#import "runtime/apple/Displays.hpp"
#import "runtime/apple/Gamepads.hpp"
#import "runtime/apple/HaylenScrollGesture.h"
#import "runtime/apple/Orientation.hpp"
#import "runtime/apple/Splash.hpp"
#import "runtime/apple/TextInput.hpp"
#import "runtime/apple/Theme.hpp"
#import "runtime/sdl/apple/HaylenRootViewController.h"
#import "runtime/sdl/apple/HaylenSceneDelegate.h"
#endif

namespace haylen::platform::sdl::apple {

Application::Application(std::shared_ptr<platform::apple::Accessibility> screenReaders, std::shared_ptr<platform::apple::NativeViews> views, std::shared_ptr<platform::apple::Plugins> nativePlugins) : accessibility(std::move(screenReaders)), nativeViews(std::move(views)), plugins(std::move(nativePlugins)) {}

// The parts reach the application, which lives as long as the process that keeps it among the capabilities of its runtime. The application of macOS reads the scrolls of trackpads with their phases on its own. UIKit apps take their typed text from the native field alone, and the runtime reads the scrolls of a pointer that the scene does not lock from UIKit, so the wheel of SDL reports only the scrolls of a locked pointer and of the mice of tvOS there.
Runtime::Parts Application::getRuntimeParts() {
    Runtime::Parts parts{
        .prepare = [this] { prepare(); },
        .hearPlayer = [this](const core::EmbeddingClient::Report& report) { hearPlayer(report); },
        .initialize = [this](Runtime& runtime) { startPacing(runtime); },
        .prepareWindow = [this](const core::AppConfig& config) { prepareWindow(config); },
        .start = [this](Runtime& runtime) { finishLaunching(runtime); },
        .renewMetalLayer = [this](SDL_MetalView view) { return renewMetalLayer(view); },
    };
#if TARGET_OS_OSX || TARGET_OS_TV
    parts.isTextFieldFocused = &Application::isTextFieldFocused;
#endif
#if TARGET_OS_OSX
    parts.mapGamepads = &KnownGamepads::add;
    parts.readsWheel = false;
    parts.followOutputWindow = [this](std::uint32_t output, const sdl::OutputWindows::Followed& window) { followOutputWindow(output, (__bridge NSWindow*)window.handle); };
    parts.releaseOutputWindow = [this](std::uint32_t output) { releaseOutputWindow(output); };
#else
    parts.followFrame = [this] { followFrame(); };
    parts.readsText = false;
#endif
    return parts;
}

#if TARGET_OS_OSX
void Application::followOutputWindow(std::uint32_t output, NSWindow* window) {
    nativeViews->attachOutput(output, window.contentView);
    accessibility->attachOutput(output, window, nativeViews->findLayer(output));
}

void Application::releaseOutputWindow(std::uint32_t output) {
    accessibility->detachOutput(output);
    nativeViews->detachOutput(output);
}
#endif

#if TARGET_OS_OSX
void Application::coverContent(NSView* content) {
#else
void Application::coverContent(UIView* content) {
#endif
    nativeViews->attach(content);
    accessibility->attach(content, nativeViews->getLayer());
    [plugins->getOverlay() attachToView:content];
}

// The view of SDL keeps its place, since the native views, the overlay, the gestures and the elements of screen readers hang on it on UIKit.
#if TARGET_OS_OSX
void* Application::renewMetalLayer(SDL_MetalView view) {
    NSView* former = (__bridge NSView*)view;
    if (gpu::metal::WindowLayer::offersDrawables((__bridge void*)(renewed != nil ? renewed.layer : former.layer))) {
        return nullptr;
    }

    NSView* content = former.superview;
    former.hidden = YES;
    [renewed removeFromSuperview];
    renewed = [[HaylenMetalLayerView alloc] initWithFrame:content.bounds];
    renewed.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    renewed.layer.contentsScale = former.layer.contentsScale;
    [content addSubview:renewed positioned:NSWindowBelow relativeTo:nil];
    return (__bridge void*)renewed.layer;
}
#else
void* Application::renewMetalLayer(SDL_MetalView view) {
    UIView* content = (__bridge UIView*)view;
    if (gpu::metal::WindowLayer::offersDrawables((__bridge void*)(renewed != nil ? renewed.layer : content.layer))) {
        return nullptr;
    }

    content.layer.contents = nil;
    [renewed removeFromSuperview];
    renewed = [[HaylenMetalLayerView alloc] initWithFrame:content.bounds];
    renewed.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    renewed.layer.contentsScale = content.layer.contentsScale;
    [content insertSubview:renewed atIndex:0];
    return (__bridge void*)renewed.layer;
}
#endif

void Application::followScreen() {
    [pacer followScreen];
}

// The pacer paces the window through the device of each app that starts and the ones that replace it, and through nothing once the app stopped and its device is gone.
void Application::hearPlayer(const core::EmbeddingClient::Report& report) {
    if (report.kind == core::EmbeddingClient::ReportKind::Started || report.kind == core::EmbeddingClient::ReportKind::DeviceChanged) {
        [pacer followDevice:Player::getGpuDevice()];
        return;
    }

    if (report.kind == core::EmbeddingClient::ReportKind::FrameFinished) {
        nativeViews->commitTransaction();
        return;
    }

    if (report.kind == core::EmbeddingClient::ReportKind::Stopped) {
        nativeViews->commitTransaction();
        [pacer followDevice:nullptr];
    }
}

// The frames come from a display link as events, so the main thread waits between the frames in the run loop of AppKit or UIKit.
void Application::startPacing(Runtime& runtime) {
    runtime.setPacer(std::make_unique<FramePacer>(pacer, [&runtime] { runtime.playOfferedFrame(); }));
}

#if TARGET_OS_OSX
void Application::prepare() {
    delegate = [HaylenAppDelegate new];
    [NSApplication sharedApplication];
    NSApp.activationPolicy = NSApplicationActivationPolicyRegular;
    NSApp.delegate = delegate;
}

// The scrolls of the window reach the app in the order of the events that SDL reads, with the phases of the trackpad that SDL leaves out. A window that stays hidden until its first complete frame shows nothing yet, so its first frames come from the timer of the pacer, as the frames of every window that shows nothing do.
void Application::finishLaunching(Runtime& runtime) {
    [NSApp finishLaunching];
    platform::apple::Scroll::watch([&runtime](const Event& event) { runtime.post(event); });
    runtime.followVisibility();
    runtime.followScreen();
}

void Application::prepareWindow(const core::AppConfig&) {}

bool Application::isTextFieldFocused() {
    NSWindow* window = (__bridge NSWindow*)NativeWindow::getHandle();
    return [window.firstResponder isKindOfClass:HaylenFieldEditor.class];
}
#else
// SDL names the class that UIKit creates as the delegate of the application through a class method of its own delegate, which names the delegate of Haylen instead. SDL takes every orientation, so it never turns the size of the window it opens, and once the window opened its view controller and the application delegate answer UIKit with the orientations of `haylen.json` or of the lock of the app.
// A hold of the engine that a plugin makes before any scene of the window connected, such as in the scene of the car display of CarPlay, starts the app.
void Application::prepare() {
    const IMP name = imp_implementationWithBlock(^NSString*(id) { return NSStringFromClass(HaylenSceneDelegate.class); });
    class_replaceMethod(object_getClass(HaylenSceneDelegate.superclass), @selector(getSceneDelegateClassName), name, "@@:");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown");
    Player::getKernel().getEngineHolds().setWake([this] { wake(); });
    platform::Process::getCurrent().getCapabilities().get<platform::apple::BackgroundTaskFrames>().watch();
}

bool Application::takeStart() noexcept {
    return !std::exchange(started, true);
}

void Application::awaitWindow(HaylenSceneDelegate* scene) {
    [waiting addObject:scene];
}

HaylenSceneDelegate* Application::takeWaitingScene() {
    HaylenSceneDelegate* scene = waiting.anyObject;
    [waiting removeAllObjects];
    return scene;
}

// A hold on the main thread starts the app at once, so the scene that holds it can add its display to the app that runs, and a hold on another thread starts it at the next turn of the main run loop.
void Application::wake() {
    if (NSThread.isMainThread) {
        startForHold();
        return;
    }

    // clang-format off
    dispatch_async(dispatch_get_main_queue(), ^{
      BoundaryGuard::run("the start of the app for a hold of the engine", [this] { startForHold(); });
    });
    // clang-format on
}

// SDL runs the app from the resources of the bundle, as it does when the scene of the window connects: it marks the main function ready and pumps the events of UIKit while the app initializes. The main callbacks then run from the run loop of UIKit.
void Application::startForHold() {
    if (!takeStart()) {
        return;
    }

    [NSFileManager.defaultManager changeCurrentDirectoryPath:NSBundle.mainBundle.resourcePath];
    SDL_SetMainReady();
    SDL_SetiOSEventPump(true);
    static_cast<void>(Runtime::enterMainCallbacks());
    SDL_SetiOSEventPump(false);
}

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
void Application::prepareWindow(const core::AppConfig& config) {
    platform::Process::getCurrent().getCapabilities().get<platform::apple::Orientation>().prepare(config.orientation);
}
#else
void Application::prepareWindow(const core::AppConfig&) {}
#endif

// The view of the app holds the overlay of the plugins and the elements of screen readers, and above them the launch screen until the splash ends, reads the scrolls of a pointer, takes the files that fall on it and, outside tvOS, hands the buttons of controllers to GameController alone. The view controller of SDL answers UIKit with the preferred focus, the status bar and the orientations of the app, and the plugins hear the scene connect once the window of the app is in it.
void Application::finishLaunching(Runtime& runtime) {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    // A window that SDL opened for a hold of the engine lies in no scene, or in a scene that SDL found and that does not hold the window of the app, such as one of an external display, which it leaves.
    if (![window.windowScene.delegate isKindOfClass:HaylenSceneDelegate.class]) {
        window.windowScene = nil;
    }

    object_setClass(window.rootViewController, HaylenRootViewController.class);
    UIView* content = window.rootViewController.view;
    coverContent(content);
    platform::Process::getCurrent().getCapabilities().get<platform::apple::Splash>().cover(window.rootViewController);
    platform::apple::Theme::observe(window);
#if !TARGET_OS_TV
    HaylenScrollGesture* scrolls = [[HaylenScrollGesture alloc] initWithDelivery:[&runtime](const Event& event) { runtime.post(event); }];
    [content addGestureRecognizer:scrolls];
    [fileDrop attachToView:content];
    platform::apple::Gamepads::claim(content);
#endif
    [HaylenSceneDelegate placeWindow:window];
#if TARGET_OS_TV
    runtime.filterBack();
    controllerInput.watch(runtime);
#endif
}

#if TARGET_OS_TV
bool Application::isTextFieldFocused() {
    return Process::getCurrent().getCapabilities().get<platform::apple::TextInput>().isKeyboardUp();
}
#endif

void Application::followFrame() {
#if !TARGET_OS_VISION
    Process::getCurrent().getCapabilities().get<platform::apple::Displays>().followHeadroom();
#endif
#if TARGET_OS_TV
    controllerInput.follow();
#endif
#if !defined(NDEBUG)
    checkSurface();
#endif
}

void Application::checkSurface() {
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
    surfaceCheck.check({
        .window = {static_cast<float>(windowSize.width), static_cast<float>(windowSize.height)},
        .view = {static_cast<float>(viewSize.width), static_cast<float>(viewSize.height)},
        .scale = static_cast<float>(layer.contentsScale),
        .drawable = {static_cast<float>(drawable.width), static_cast<float>(drawable.height)},
    });
}
#endif

} // namespace haylen::platform::sdl::apple
