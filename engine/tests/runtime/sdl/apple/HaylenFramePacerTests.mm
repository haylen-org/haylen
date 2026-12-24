#import <AppKit/AppKit.h>
#include <gtest/gtest.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>

#include "runtime/Process.hpp"
#import "runtime/sdl/apple/HaylenFramePacer.h"
#include "support/MinimalRuntime.hpp"
#include "support/ScaledWindow.hpp"

// What the pacer asks of a window of AppKit, on an object that shows nothing.
@interface HaylenDraggedWindow : NSObject

@property(nonatomic) BOOL inLiveResize;
@property(nonatomic, readonly) NSScreen* screen;

@end

@implementation HaylenDraggedWindow

- (NSScreen*)screen {
    return nil;
}

@end

namespace haylen::platform::sdl::apple {

// AppKit holds the main callbacks of SDL while the person drags an edge of the window, and the timer that SDL runs them from hands out the new size before the frame, whose drawable then no longer fits.
TEST(HaylenFramePacerTest, PlaysTheFramesOfALiveResizeAsTheyCome) {
    Process process{test::MinimalRuntime::get()};
    test::ScaledWindow window;
    HaylenDraggedWindow* dragged = [HaylenDraggedWindow new];
    window.setHandle((__bridge void*)dragged);
    process.setWindow(&window);
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS));

    int played = 0;
    const std::uint32_t wakeType = SDL_RegisterEvents(1);
    HaylenFramePacer* pacer = [HaylenFramePacer new];
    // clang-format off
    [pacer startWithWakeType:wakeType play:[&played] { ++played; }];
    // clang-format on
    dragged.inLiveResize = YES;
    [pacer paceAtRate:0 hiddenRate:200 hidden:YES];
    NSDate* const resizeDeadline = [NSDate dateWithTimeIntervalSinceNow:10.0];
    while (played < 3 && resizeDeadline.timeIntervalSinceNow > 0.0) {
        [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
    }

    EXPECT_GE(played, 3);
    EXPECT_FALSE(SDL_HasEvent(wakeType));

    // Once the person let go, the frames wake the main callbacks again.
    dragged.inLiveResize = NO;
    const int before = played;
    NSDate* const wakeDeadline = [NSDate dateWithTimeIntervalSinceNow:10.0];
    while (!SDL_HasEvent(wakeType) && wakeDeadline.timeIntervalSinceNow > 0.0) {
        [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
    }

    EXPECT_TRUE(SDL_HasEvent(wakeType));
    EXPECT_EQ(played, before);

    [pacer stop];
    SDL_FlushEvent(wakeType);
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    process.setWindow(nullptr);
}

} // namespace haylen::platform::sdl::apple
