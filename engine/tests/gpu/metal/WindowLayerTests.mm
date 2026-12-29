#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <gtest/gtest.h>

#include "gpu/metal/WindowLayer.hpp"

namespace haylen::gpu::metal {

// A layer that lost some of its drawables for good still hands out the others at once, so the check asks for all that should be free. No display holds one of this layer, so two of its three are lost.
TEST(WindowLayerTest, TellsALayerThatLostADrawableFromOneThatHasThemAll) {
    CAMetalLayer* layer = [CAMetalLayer layer];
    layer.device = MTLCreateSystemDefaultDevice();
    layer.drawableSize = CGSizeMake(32, 24);
    id<MTLCommandQueue> queue = [layer.device newCommandQueue];
    for (int frame = 0; frame < 6; ++frame) {
        @autoreleasepool {
            id<MTLCommandBuffer> commands = [queue commandBuffer];
            [commands presentDrawable:[layer nextDrawable]];
            [commands commit];
            [commands waitUntilCompleted];
        }
    }

    EXPECT_TRUE(WindowLayer::offersDrawables((__bridge void*)layer));
    EXPECT_TRUE(WindowLayer::offersDrawables((__bridge void*)layer)) << "The check kept a drawable.";

    NSMutableArray<id<CAMetalDrawable>>* lost = [NSMutableArray array];
    @autoreleasepool {
        [lost addObject:[layer nextDrawable]];
        [lost addObject:[layer nextDrawable]];
    }

    EXPECT_FALSE(WindowLayer::offersDrawables((__bridge void*)layer));
}

TEST(WindowLayerTest, TakesALayerWithoutADeviceForOneThatOffersNothing) {
    EXPECT_FALSE(WindowLayer::offersDrawables((__bridge void*)[CAMetalLayer layer]));
}

} // namespace haylen::gpu::metal
