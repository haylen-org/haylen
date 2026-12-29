#include "gpu/metal/WindowLayer.hpp"

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

namespace haylen::gpu::metal {

bool WindowLayer::offersDrawables(void* layer) {
    CAMetalLayer* asked = (__bridge CAMetalLayer*)layer;
    const NSUInteger free = asked.maximumDrawableCount - 1;
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    @autoreleasepool {
        NSMutableArray<id<CAMetalDrawable>>* held = [NSMutableArray arrayWithCapacity:free];
        while (held.count < free) {
            id<CAMetalDrawable> drawable = [asked nextDrawable];
            if (drawable == nil) {
                return false;
            }

            [held addObject:drawable];
        }
    }

    return std::chrono::steady_clock::now() - start < kLimit;
}

} // namespace haylen::gpu::metal
