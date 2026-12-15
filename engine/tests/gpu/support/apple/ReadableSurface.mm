#include "gpu/support/ReadableSurface.hpp"

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <thread>

// A Metal layer outside every window that keeps the last drawable it handed out and lets a blit read it, which the device keeps for presenting alone otherwise.
@interface HaylenReadableLayer : CAMetalLayer
@property(nonatomic, strong, nullable) id<CAMetalDrawable> lastDrawable;
@end

@implementation HaylenReadableLayer

- (void)setFramebufferOnly:(BOOL)framebufferOnly {
    [super setFramebufferOnly:NO];
}

- (nullable id<CAMetalDrawable>)nextDrawable {
    id<CAMetalDrawable> next = [super nextDrawable];
    self.lastDrawable = next;
    return next;
}

@end

namespace haylen::test {

// The layer of the surface and the copy of its middle pixel, which runs on a queue of its own.
class ReadableSurface::Native final {
  public:
    Native(int imageWidth, int imageHeight) : layer([HaylenReadableLayer layer]), width(imageWidth), height(imageHeight) {
        layer.drawableSize = CGSizeMake(width, height);
    }

    [[nodiscard]] gpu::Surface describe() const noexcept {
        return {.kind = gpu::Surface::Kind::MetalLayer, .layer = (__bridge void*)layer};
    }

    // Reads the middle of the last drawable that the device took, which shows the frame once the device finished drawing it.
    [[nodiscard]] std::optional<math::Color> readMiddle() {
        id<CAMetalDrawable> lastDrawable = layer.lastDrawable;
        if (lastDrawable == nil) {
            return std::nullopt;
        }

        id<MTLDevice> device = layer.device;
        id<MTLCommandQueue> queue = [device newCommandQueue];
        id<MTLBuffer> buffer = [device newBufferWithLength:kBytes options:MTLResourceStorageModeShared];
        id<MTLCommandBuffer> commands = [queue commandBuffer];
        id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
        const MTLOrigin middle = MTLOriginMake(static_cast<NSUInteger>(width / 2), static_cast<NSUInteger>(height / 2), 0);
        [blit copyFromTexture:lastDrawable.texture sourceSlice:0 sourceLevel:0 sourceOrigin:middle sourceSize:MTLSizeMake(1, 1, 1) toBuffer:buffer destinationOffset:0 destinationBytesPerRow:kBytes destinationBytesPerImage:kBytes];
        [blit endEncoding];
        [commands commit];
        [commands waitUntilCompleted];

        // The layer stores blue, green, red and alpha.
        const auto* bytes = static_cast<const std::uint8_t*>(buffer.contents);
        return math::Color{bytes[2] / 255.0F, bytes[1] / 255.0F, bytes[0] / 255.0F, bytes[3] / 255.0F};
    }

  private:
    static constexpr NSUInteger kBytes = 4;

    HaylenReadableLayer* layer;
    int width;
    int height;
};

ReadableSurface::ReadableSurface(const gpu::Device& device, OffscreenSurface&, int width, int height) {
    if (device.getApi() != gpu::Device::Api::Metal) {
        throw std::runtime_error("Apple platforms draw only through Metal.");
    }

    native = std::make_unique<Native>(width, height);
    surface = native->describe();
    surface.size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height};
}

ReadableSurface::~ReadableSurface() = default;

std::optional<math::Color> ReadableSurface::readMiddle() {
    return native->readMiddle();
}

} // namespace haylen::test
