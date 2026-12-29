#pragma once

#import <Foundation/Foundation.h>

#include <cstdint>
#include <functional>

namespace haylen::gpu {
class Device;
}

// The source of the frames of an Apple app on the main run loop, which `haylen::platform::sdl::apple::FramePacer` drives. While the window shows, a frame comes when the GPU device offers the next drawable of the window, or at a refresh of a display link of the pacer where the device paces nothing, and while a macOS window shows nothing or no screen shows it, which no display paces, a frame comes from a timer. A UIKit window that lies in no scene takes no frames. Each frame wakes the wait of the main callbacks of SDL with one event, which the runtime receives before the next one. While the person drags an edge of a macOS window, AppKit holds the main callbacks, and each frame plays at once instead.
@interface HaylenFramePacer : NSObject

- (void)startWithWakeType:(std::uint32_t)wakeType play:(std::function<void()>)play;
- (void)paceAtRate:(int)rate hiddenRate:(int)hiddenRate hidden:(BOOL)hidden;
- (void)followDevice:(haylen::gpu::Device*)device;
- (void)followScreen;
- (void)receiveWake;
- (BOOL)takeFrame;

// Whether the layer of the window stopped offering drawables since the last call, although the display went on.
- (BOOL)takeQuietLayer;
- (void)stop;

@end
