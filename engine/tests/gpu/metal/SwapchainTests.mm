#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <gtest/gtest.h>

#include <cstdint>

#include "gpu/RetireQueue.hpp"
#include "gpu/metal/Swapchain.hpp"

// A Metal layer outside every window that counts the drawables that it hands out.
@interface HaylenCountingLayer : CAMetalLayer
@property(nonatomic) int taken;
@end

@implementation HaylenCountingLayer

- (nullable id<CAMetalDrawable>)nextDrawable {
    ++self.taken;
    return [super nextDrawable];
}

@end

namespace haylen::gpu::metal {

class SwapchainTest : public testing::Test {
  protected:
    void attach(int width, int height) {
        swapchain.attach({.kind = SurfaceKind::MetalLayer, .layer = (__bridge void*)layer, .size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}});
    }

    // Ends the frame as the device does, with its commands committed after the present.
    [[nodiscard]] bool present() {
        id<MTLCommandBuffer> commands = [queue commandBuffer];
        const bool shown = swapchain.present(commands, false);
        [commands commit];
        [commands waitUntilCompleted];
        ++frame;
        retired.release(frame, [](id) {});
        return shown;
    }

    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    id<MTLCommandQueue> queue = [device newCommandQueue];
    HaylenCountingLayer* layer = [HaylenCountingLayer layer];
    RetireQueue<id> retired;
    std::uint64_t frame = 1;
    Swapchain swapchain{device, retired, frame, 1, false, false, false};
};

// The layer has few drawables, so a frame takes one only as the first of its passes draws into the window, its other passes share that one, and a frame that draws nothing there takes none.
TEST_F(SwapchainTest, TakesOneDrawableForEachFrameThatDrawsIntoTheWindow) {
    attach(32, 24);
    EXPECT_EQ(layer.maximumDrawableCount, 3U);
    EXPECT_EQ(layer.taken, 0);
    for (int drawn = 1; drawn <= 5; ++drawn) {
        ASSERT_TRUE(swapchain.acquire());
        id<CAMetalDrawable> taken = swapchain.getDrawable();
        ASSERT_TRUE(swapchain.acquire());
        EXPECT_EQ(swapchain.getDrawable(), taken);
        EXPECT_EQ(layer.taken, drawn);
        EXPECT_TRUE(present());
        EXPECT_FALSE(swapchain.isDrawn());
        EXPECT_FALSE(present());
        EXPECT_EQ(layer.taken, drawn);
    }

    swapchain.resize({.width = 64, .height = 48, .windowWidth = 64, .windowHeight = 48});
    ASSERT_TRUE(swapchain.acquire());
    EXPECT_EQ(swapchain.getDrawable().texture.width, 64U);
    EXPECT_TRUE(present());
}

TEST_F(SwapchainTest, TakesNoDrawableForAWindowWithoutPixels) {
    attach(0, 0);
    EXPECT_FALSE(swapchain.acquire());
    EXPECT_EQ(layer.taken, 0);
    EXPECT_FALSE(present());
}

} // namespace haylen::gpu::metal
