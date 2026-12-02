#include "gpu/webgpu/ReadbackBuffer.hpp"

#include <memory>
#include <stdexcept>
#include <string>

#include "gpu/webgpu/Conversion.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::gpu::webgpu {

ReadbackBuffer::ReadbackBuffer(WGPUDevice device, std::uint64_t bytes, std::string_view label) : size(bytes) {
    WGPUBufferDescriptor descriptor = WGPU_BUFFER_DESCRIPTOR_INIT;
    descriptor.label = Conversion::toText(label);
    descriptor.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
    descriptor.size = size;
    mapping->buffer = wgpuDeviceCreateBuffer(device, &descriptor);
}

ReadbackBuffer::~ReadbackBuffer() {
    if (mapping->state == State::Mapping) {
        mapping->abandoned = true;
        return;
    }

    destroy(mapping->buffer);
}

void ReadbackBuffer::destroy(WGPUBuffer buffer) noexcept {
    wgpuBufferDestroy(buffer);
    wgpuBufferRelease(buffer);
}

WGPUBuffer ReadbackBuffer::getBuffer() const noexcept {
    return mapping->buffer;
}

void ReadbackBuffer::submit(WGPUQueue queue, WGPUCommandEncoder encoder) {
    WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
    wgpuQueueSubmit(queue, 1, &commands);
    wgpuCommandBufferRelease(commands);
    wgpuCommandEncoderRelease(encoder);

    WGPUBufferMapCallbackInfo callback = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
    callback.mode = WGPUCallbackMode_AllowSpontaneous;
    callback.callback = &ReadbackBuffer::receiveMapping;
    callback.userdata1 = std::make_unique<std::shared_ptr<BufferState>>(mapping).release();
    wgpuBufferMapAsync(mapping->buffer, WGPUMapMode_Read, 0, static_cast<std::size_t>(size), callback);
}

// The callback takes back the share of the mapping that it was handed, and destroys the buffer of a readback that went before the mapping ended.
void ReadbackBuffer::receiveMapping(WGPUMapAsyncStatus status, WGPUStringView, void* first, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const std::unique_ptr<std::shared_ptr<BufferState>> held(static_cast<std::shared_ptr<BufferState>*>(first));
        BufferState& ended = **held;
        ended.state = status == WGPUMapAsyncStatus_Success ? State::Mapped : State::Failed;
        if (ended.abandoned) {
            destroy(ended.buffer);
        }
    });
    // clang-format on
}

std::optional<std::span<const std::byte>> ReadbackBuffer::getMapped(std::string_view failure) const {
    switch (mapping->state) {
    case State::Mapping:
    case State::Delivered:
        return std::nullopt;
    case State::Failed:
        throw std::runtime_error(std::string(failure));
    case State::Mapped:
        break;
    }

    const auto* mapped = static_cast<const std::byte*>(wgpuBufferGetConstMappedRange(mapping->buffer, 0, static_cast<std::size_t>(size)));
    return std::span<const std::byte>(mapped, static_cast<std::size_t>(size));
}

void ReadbackBuffer::deliver() noexcept {
    wgpuBufferUnmap(mapping->buffer);
    mapping->state = State::Delivered;
}

} // namespace haylen::gpu::webgpu
