#pragma once

#import <Foundation/Foundation.h>

#include <cstdint>
#include <functional>

namespace haylen::gpu {
class Device;
}

// The source of the frames of an Apple app on the main run loop, which `haylen::platform::sdl::apple::FramePacer` drives. While the window shows, a frame comes at a refresh of a display link of the pacer, or when the GPU device offers it where the device paces the window itself, and while a macOS window shows nothing or no screen shows it, which no display paces, a frame comes from a timer. A UIKit window that lies in no scene takes no frames. Each frame wakes the wait of the main callbacks of SDL with one event, which the runtime receives before the next one. While the person drags an edge of a macOS window, AppKit holds the main callbacks, and each frame plays at once instead.
@interface HaylenFramePacer : NSObject

// When the display shows the frame that came last, or when it came where no display link paces the window, in nanoseconds of the clock of SDL.
@property(nonatomic, readonly) std::uint64_t frameTime;

- (void)startWithWakeType:(std::uint32_t)wakeType play:(std::function<void()>)play;
- (void)paceAtRate:(int)rate hiddenRate:(int)hiddenRate hidden:(BOOL)hidden;
- (void)followDevice:(haylen::gpu::Device*)device;
- (void)followScreen;
- (void)receiveWake;
- (BOOL)takeFrame;
- (void)stop;

@end
