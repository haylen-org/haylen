#include "gpu/support/metal/MetalImageOwner.hpp"

#import <Metal/Metal.h>

#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace haylen::test {

class MetalImageOwner::Native final {
  public:
    id<MTLDevice> device = nil;
    id<MTLCommandQueue> queue = nil;
    id<MTLTexture> texture = nil;
};

MetalImageOwner::MetalImageOwner(const gpu::NativeHandles& handles, const Layout& value) : ImageOwner(value), native(std::make_unique<Native>()) {
    native->device = (__bridge id<MTLDevice>)reinterpret_cast<void*>(static_cast<std::uintptr_t>(handles.device));
    native->queue = (__bridge id<MTLCommandQueue>)reinterpret_cast<void*>(static_cast<std::uintptr_t>(handles.queue));
    @autoreleasepool {
        const MTLPixelFormat format = layout.depth ? MTLPixelFormatDepth32Float : MTLPixelFormatRGBA8Unorm;
        MTLTextureDescriptor* description = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:static_cast<NSUInteger>(layout.width) height:static_cast<NSUInteger>(layout.height) mipmapped:NO];
        if (layout.cube) {
            description.textureType = MTLTextureTypeCube;
        } else if (layout.layers > 1) {
            description.textureType = MTLTextureType2DArray;
            description.arrayLength = static_cast<NSUInteger>(layout.layers);
        }

        description.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        description.storageMode = MTLStorageModePrivate;
        native->texture = [native->device newTextureWithDescriptor:description];
    }

    if (native->texture == nil) {
        throw std::runtime_error("Metal made no texture for the test.");
    }
}

MetalImageOwner::~MetalImageOwner() = default;

std::uint64_t MetalImageOwner::getHandle() const {
    return reinterpret_cast<std::uintptr_t>((__bridge void*)native->texture);
}

// The queue of the device runs its command buffers in the order they were committed, so the blit reads what the frames of the device drew. The pool lets go of the command buffer of the blit, which holds the texture, before the call returns.
std::vector<std::uint8_t> MetalImageOwner::read(int layer) {
    const NSUInteger rowBytes = static_cast<NSUInteger>(layout.width) * 4U;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(rowBytes) * static_cast<std::size_t>(layout.height));
    @autoreleasepool {
        id<MTLBuffer> buffer = [native->device newBufferWithLength:pixels.size() options:MTLResourceStorageModeShared];
        id<MTLCommandBuffer> commands = [native->queue commandBuffer];
        if (buffer == nil || commands == nil) {
            throw std::runtime_error("Metal made no buffer that the test reads.");
        }

        id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
        [blit copyFromTexture:native->texture sourceSlice:static_cast<NSUInteger>(layer) sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(static_cast<NSUInteger>(layout.width), static_cast<NSUInteger>(layout.height), 1) toBuffer:buffer destinationOffset:0 destinationBytesPerRow:rowBytes destinationBytesPerImage:pixels.size()];
        [blit endEncoding];
        [commands commit];
        [commands waitUntilCompleted];
        if (commands.status != MTLCommandBufferStatusCompleted) {
            throw std::runtime_error("The queue of the device ran no blit of the test.");
        }

        std::memcpy(pixels.data(), buffer.contents, pixels.size());
    }

    return pixels;
}

// Metal counts the references to the texture, so the texture goes with the last reference of its owner only once the device and the command buffers of its frames let go of it.
::testing::AssertionResult MetalImageOwner::release() {
    __weak id<MTLTexture> watched = native->texture;
    native->texture = nil;
    if (watched != nil) {
        return ::testing::AssertionFailure() << "Something besides its owner still holds the texture.";
    }

    return ::testing::AssertionSuccess();
}

} // namespace haylen::test
