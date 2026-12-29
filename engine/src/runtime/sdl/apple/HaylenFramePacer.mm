#import "runtime/sdl/apple/HaylenFramePacer.h"

#import <QuartzCore/CADisplayLink.h>
#include <TargetConditionals.h>
#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

#include <algorithm>
#include <utility>

#include <SDL3/SDL_events.h>

#include "haylen/gpu/Device.hpp"
#include "runtime/NativeWindow.hpp"

using haylen::platform::NativeWindow;

@implementation HaylenFramePacer {
    CADisplayLink* displayLink;
    NSTimer* timer;
#if TARGET_OS_OSX
    NSScreen* screen;
#else
    UIWindowScene* __weak scene;
#endif
    haylen::gpu::Device* device;
    std::uint32_t wakeType;
    std::function<void()> playFrame;
    int rate;
    int hiddenRate;
    BOOL hidden;
    BOOL running;
    // Whether the device paces the window now, which then stops when the pacer changes how it paces, and the seconds that the display went on for since its last frame.
    BOOL devicePaces;
    double quietSeconds;
    BOOL layerQuiet;
    // Whether a frame came that the runtime has not taken yet, and whether the event that wakes the main callbacks waits in the queue of SDL, so a frame that comes before the runtime received it adds no other.
    BOOL frameDue;
    BOOL wakePending;
}

- (void)startWithWakeType:(std::uint32_t)type play:(std::function<void()>)play {
    wakeType = type;
    playFrame = std::move(play);
    running = YES;
    [self restart];
}

- (void)paceAtRate:(int)value hiddenRate:(int)hiddenValue hidden:(BOOL)isHidden {
    if (value == rate && hiddenValue == hiddenRate && isHidden == hidden) {
        return;
    }

    rate = value;
    hiddenRate = hiddenValue;
    hidden = isHidden;
    [self restart];
}

// A device that went away took its pacing with it, so the pacer asks only the new one.
- (void)followDevice:(haylen::gpu::Device*)value {
    devicePaces = NO;
    device = value;
    [self restart];
}

- (void)followScreen {
#if TARGET_OS_OSX
    if ([self currentScreen] != screen) {
        [self restart];
    }
#else
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    if (window.windowScene != scene) {
        [self restart];
    }
#endif
}

- (void)receiveWake {
    wakePending = NO;
}

- (BOOL)takeFrame {
    const BOOL due = frameDue;
    frameDue = NO;
    return due;
}

- (BOOL)takeQuietLayer {
    const BOOL quiet = layerQuiet;
    layerQuiet = NO;
    return quiet;
}

- (void)stop {
    running = NO;
    [self invalidate];
}

#if TARGET_OS_OSX
// The screen of the window, or the main screen before the window opens. A window that stays hidden until its first complete frame lies on a screen already.
- (NSScreen*)currentScreen {
    NSWindow* window = (__bridge NSWindow*)NativeWindow::getHandle();
    return window != nil ? window.screen : NSScreen.mainScreen;
}
#endif

// The highest refresh of the screen of the window, or 0 where the system names none, such as on visionOS and before the window of UIKit opens, whose display links then run at the refresh that the system picks.
- (int)maximumRate {
#if TARGET_OS_OSX
    return screen != nil ? static_cast<int>(screen.maximumFramesPerSecond) : 0;
#elif TARGET_OS_VISION
    return 0;
#else
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    return window != nil ? static_cast<int>(window.windowScene.screen.maximumFramesPerSecond) : 0;
#endif
}

// The display links ask for the rate of the app, or for the highest refresh of the screen without one. A macOS window that shows nothing takes its frames from the timer, which ticks in every mode of the run loop like the display links, so the frames of a live resize come at the refreshes too.
- (void)restart {
    [self invalidate];
    if (!running) {
        return;
    }

#if TARGET_OS_OSX
    screen = [self currentScreen];
    if (hidden || screen == nil) {
        // clang-format off
        timer = [NSTimer timerWithTimeInterval:1.0 / hiddenRate repeats:YES block:^(NSTimer*) {
            [self arrive];
        }];
        // clang-format on
        [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
        return;
    }
#else
    // A window that lies in no scene, such as the one of an app that a hold of the engine started before the scene of its window, shows on no screen, so the frames of the app come from what runs an app without a window.
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    scene = window.windowScene;
    if (window != nil && scene == nil) {
        return;
    }
#endif

    __weak HaylenFramePacer* weakSelf = self;
    devicePaces = device != nullptr && device->paceWindow([self preferredRate], [weakSelf] { [weakSelf arrive]; }) ? YES : NO;
    if (devicePaces) {
        constexpr int kWatchRate = 10;
        quietSeconds = 0.0;
        [self openDisplayLink:@selector(watch:) atRate:kWatchRate];
        return;
    }

    [self openDisplayLink:@selector(refresh:) atRate:[self preferredRate]];
}

- (int)preferredRate {
    const int maximum = [self maximumRate];
    return rate > 0 && maximum > 0 ? std::min(rate, maximum) : std::max(rate, maximum);
}

- (void)openDisplayLink:(SEL)selector atRate:(int)asked {
#if TARGET_OS_OSX
    displayLink = [screen displayLinkWithTarget:self selector:selector];
#else
    displayLink = [CADisplayLink displayLinkWithTarget:self selector:selector];
#endif
    const auto range = static_cast<float>(asked);
    displayLink.preferredFrameRateRange = asked > 0 ? CAFrameRateRangeMake(range, range, range) : CAFrameRateRangeDefault;
    [displayLink addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

// A layer whose drawables the system keeps offers no frame, so an app that only waited for them would stand still without a word. The frames then come from a display link of the pacer, and the device finds in them that the layer gives nothing. This display link stops with the display and with an app in the background, as the one of the device does, so only a layer that stays quiet while the display goes on counts, by the refreshes that the display made and not by the time that passed.
- (void)watch:(CADisplayLink*)sender {
    constexpr double kQuietLimit = 2.0;
    quietSeconds += sender.targetTimestamp - sender.timestamp;
    if (quietSeconds < kQuietLimit) {
        return;
    }

    static_cast<void>(device->paceWindow(0, {}));
    devicePaces = NO;
    layerQuiet = YES;
    [displayLink invalidate];
    [self openDisplayLink:@selector(refresh:) atRate:[self preferredRate]];
}

- (void)invalidate {
    [displayLink invalidate];
    displayLink = nil;
    [timer invalidate];
    timer = nil;
#if TARGET_OS_OSX
    screen = nil;
#else
    scene = nil;
#endif

    if (devicePaces) {
        devicePaces = NO;
        static_cast<void>(device->paceWindow(0, {}));
    }
}

- (void)refresh:(CADisplayLink*)sender {
    [self arrive];
}

// Whether the person drags an edge of the window, which keeps the main thread inside the tracking loop of AppKit.
- (BOOL)isInLiveResize {
#if TARGET_OS_OSX
    NSWindow* window = (__bridge NSWindow*)NativeWindow::getHandle();
    return window.inLiveResize;
#else
    return NO;
#endif
}

// An event that SDL cannot queue leaves the wake to the next frame. During a live resize SDL runs the main callbacks from a timer of its own, which hands out the next size of the window before the frame, and the drawable that came with the frame has the size before it and draws nothing. So the frame plays right as it comes, while its drawable fits the window that the app knows, and the timer goes on handing out the events.
- (void)arrive {
    quietSeconds = 0.0;
    frameDue = YES;
    if ([self isInLiveResize]) {
        playFrame();
        return;
    }

    if (wakePending) {
        return;
    }

    SDL_Event event{};
    event.type = wakeType;
    wakePending = SDL_PushEvent(&event) ? YES : NO;
}

@end
