#include "gpu/support/webgpu/WebGpuImageOwner.hpp"

#include <cstddef>
#include <cstring>
#include <stdexcept>

#include "support/EventLoop.hpp"

namespace haylen::test {

WebGpuImageOwner::WebGpuImageOwner(const gpu::NativeHandles& handles, const Layout& value) : ImageOwner(value), device(reinterpret_cast<WGPUDevice>(static_cast<std::uintptr_t>(handles.device))) {
    WGPUTextureDescriptor descriptor = WGPU_TEXTURE_DESCRIPTOR_INIT;
    descriptor.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
    descriptor.size = {.width = static_cast<std::uint32_t>(layout.width), .height = static_cast<std::uint32_t>(layout.height), .depthOrArrayLayers = static_cast<std::uint32_t>(layout.layers)};
    descriptor.format = layout.depth ? WGPUTextureFormat_Depth32Float : WGPUTextureFormat_RGBA8Unorm;
    texture = wgpuDeviceCreateTexture(device, &descriptor);
    if (texture == nullptr) {
        throw std::runtime_error("WebGPU made no texture for the test.");
    }
}

WebGpuImageOwner::~WebGpuImageOwner() {
    destroy();
}

std::uint64_t WebGpuImageOwner::getHandle() const {
    return reinterpret_cast<std::uintptr_t>(texture);
}

// The queue runs the copy after what the device submitted before, and the browser maps the buffer only in a later turn of its event loop.
std::vector<std::uint8_t> WebGpuImageOwner::read(int layer) {
    const std::uint32_t rowBytes = static_cast<std::uint32_t>(layout.width) * 4U;
    const std::uint32_t pitch = (rowBytes + kRowAlignment - 1U) / kRowAlignment * kRowAlignment;
    const std::uint64_t size = static_cast<std::uint64_t>(pitch) * static_cast<std::uint64_t>(layout.height);
    WGPUBufferDescriptor bufferDescriptor = WGPU_BUFFER_DESCRIPTOR_INIT;
    bufferDescriptor.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
    bufferDescriptor.size = size;
    WGPUBuffer buffer = wgpuDeviceCreateBuffer(device, &bufferDescriptor);

    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device, nullptr);
    WGPUTexelCopyTextureInfo from = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    from.texture = texture;
    from.origin.z = static_cast<std::uint32_t>(layer);
    WGPUTexelCopyBufferInfo to = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
    to.buffer = buffer;
    to.layout.bytesPerRow = pitch;
    to.layout.rowsPerImage = static_cast<std::uint32_t>(layout.height);
    const WGPUExtent3D extent{.width = static_cast<std::uint32_t>(layout.width), .height = static_cast<std::uint32_t>(layout.height), .depthOrArrayLayers = 1};
    wgpuCommandEncoderCopyTextureToBuffer(encoder, &from, &to, &extent);
    WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
    WGPUQueue queue = wgpuDeviceGetQueue(device);
    wgpuQueueSubmit(queue, 1, &commands);
    wgpuCommandBufferRelease(commands);
    wgpuCommandEncoderRelease(encoder);
    wgpuQueueRelease(queue);

    Mapping mapping = Mapping::Waiting;
    WGPUBufferMapCallbackInfo callback = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
    callback.mode = WGPUCallbackMode_AllowSpontaneous;
    callback.callback = &WebGpuImageOwner::receiveMapping;
    callback.userdata1 = &mapping;
    wgpuBufferMapAsync(buffer, WGPUMapMode_Read, 0, static_cast<std::size_t>(size), callback);
    const auto deadline = std::chrono::steady_clock::now() + kMapTimeout;
    while (mapping == Mapping::Waiting && std::chrono::steady_clock::now() < deadline) {
        EventLoop::yield();
    }

    std::vector<std::uint8_t> pixels;
    if (mapping == Mapping::Mapped) {
        const auto* rows = static_cast<const std::uint8_t*>(wgpuBufferGetConstMappedRange(buffer, 0, static_cast<std::size_t>(size)));
        if (rows == nullptr) {
            mapping = Mapping::Failed;
        } else {
            pixels.resize(static_cast<std::size_t>(rowBytes) * static_cast<std::size_t>(layout.height));
            for (int row = 0; row < layout.height; ++row) {
                std::memcpy(pixels.data() + (static_cast<std::size_t>(row) * rowBytes), rows + (static_cast<std::size_t>(row) * pitch), rowBytes);
            }
        }

        wgpuBufferUnmap(buffer);
    }

    // A buffer whose mapping is still pending answers its callback as it goes.
    wgpuBufferDestroy(buffer);
    wgpuBufferRelease(buffer);
    if (mapping != Mapping::Mapped) {
        throw std::runtime_error("WebGPU mapped no buffer that the test reads within ten seconds.");
    }

    return pixels;
}

// WebGPU tells nobody how many references a texture has, so the validation of the API reports a view or a bind group of the device that still uses the texture once it is destroyed.
::testing::AssertionResult WebGpuImageOwner::release() {
    destroy();
    return ::testing::AssertionSuccess();
}

void WebGpuImageOwner::receiveMapping(WGPUMapAsyncStatus status, WGPUStringView, void* first, void*) noexcept {
    *static_cast<Mapping*>(first) = status == WGPUMapAsyncStatus_Success ? Mapping::Mapped : Mapping::Failed;
}

void WebGpuImageOwner::destroy() noexcept {
    if (texture != nullptr) {
        wgpuTextureDestroy(texture);
        wgpuTextureRelease(texture);
        texture = nullptr;
    }
}

} // namespace haylen::test
