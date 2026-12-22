#include "gpu/support/webgpu/WebGpuNativeCommands.hpp"

#include <webgpu/webgpu.h>

#include <cstdint>
#include <stdexcept>

namespace haylen::test {

// WebGPU tracks how every texture is used, so a scope asks for no state.
std::uint32_t WebGpuNativeCommands::getClearState() const {
    return 0;
}

void WebGpuNativeCommands::clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) {
    auto* encoder = reinterpret_cast<WGPUCommandEncoder>(static_cast<std::uintptr_t>(scope.commands));
    auto* texture = reinterpret_cast<WGPUTexture>(static_cast<std::uintptr_t>(image.handle));
    WGPUTextureView view = wgpuTextureCreateView(texture, nullptr);
    if (view == nullptr) {
        throw std::runtime_error("WebGPU made no view that clears the image of the test.");
    }

    WGPURenderPassColorAttachment attachment = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
    attachment.view = view;
    attachment.loadOp = WGPULoadOp_Clear;
    attachment.storeOp = WGPUStoreOp_Store;
    attachment.clearValue = {.r = color.r, .g = color.g, .b = color.b, .a = color.a};
    WGPURenderPassDescriptor descriptor = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
    descriptor.colorAttachmentCount = 1;
    descriptor.colorAttachments = &attachment;
    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &descriptor);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
    wgpuTextureViewRelease(view);
}

} // namespace haylen::test
