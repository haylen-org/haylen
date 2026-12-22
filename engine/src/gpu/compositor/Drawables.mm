#import "gpu/compositor/Drawables.hpp"

#import <Metal/Metal.h>

#include <stdexcept>

namespace haylen::gpu::compositor {

Drawables::Size Drawables::getTextureSize(std::uint64_t texture) noexcept {
    const id<MTLTexture> value = (__bridge id<MTLTexture>)reinterpret_cast<void*>(static_cast<std::uintptr_t>(texture));
    return {.width = static_cast<int>(value.width), .height = static_cast<int>(value.height)};
}

Drawables::Size Drawables::getScreenSize(std::uint64_t rateMap) noexcept {
    const id<MTLRasterizationRateMap> value = (__bridge id<MTLRasterizationRateMap>)reinterpret_cast<void*>(static_cast<std::uintptr_t>(rateMap));
    const MTLSize screen = value.screenSize;
    return {.width = static_cast<int>(screen.width), .height = static_cast<int>(screen.height)};
}

bool Drawables::isDeviceOf(const NativeHandles& handles, cp_layer_renderer_t renderer) noexcept {
    const id<MTLDevice> device = cp_layer_renderer_get_device(renderer);
    return handles.api == Api::Metal && reinterpret_cast<std::uintptr_t>((__bridge void*)device) == handles.device;
}

// Command buffers of one queue run in the order they commit, and the frame committed its own before the session presents.
void Drawables::present(const NativeHandles& handles, cp_drawable_t drawable) {
    const id<MTLCommandQueue> queue = (__bridge id<MTLCommandQueue>)reinterpret_cast<void*>(static_cast<std::uintptr_t>(handles.queue));
    @autoreleasepool {
        const id<MTLCommandBuffer> commands = [queue commandBuffer];
        if (commands == nil) {
            throw std::runtime_error("The GPU could not take the command that shows the frame of the immersive space.");
        }

        commands.label = @"haylen-compositor-present";
        cp_drawable_encode_present(drawable, commands);
        [commands commit];
    }
}

} // namespace haylen::gpu::compositor
