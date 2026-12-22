#include "gpu/support/metal/MetalNativeCommands.hpp"

#import <Metal/Metal.h>

#include <cstdint>
#include <stdexcept>

namespace haylen::test {

// Metal tracks how every texture is used, so a scope asks for no state.
std::uint32_t MetalNativeCommands::getClearState() const {
    return 0;
}

void MetalNativeCommands::clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) {
    @autoreleasepool {
        id<MTLCommandBuffer> commands = (__bridge id<MTLCommandBuffer>)reinterpret_cast<void*>(static_cast<std::uintptr_t>(scope.commands));
        id<MTLTexture> texture = (__bridge id<MTLTexture>)reinterpret_cast<void*>(static_cast<std::uintptr_t>(image.handle));
        MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
        pass.colorAttachments[0].texture = texture;
        pass.colorAttachments[0].loadAction = MTLLoadActionClear;
        pass.colorAttachments[0].storeAction = MTLStoreActionStore;
        pass.colorAttachments[0].clearColor = MTLClearColorMake(color.r, color.g, color.b, color.a);
        id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
        if (encoder == nil) {
            throw std::runtime_error("Metal opened no pass that clears the image of the test.");
        }

        [encoder endEncoding];
    }
}

} // namespace haylen::test
