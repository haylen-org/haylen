#include "gpu/webgpu/Staging.hpp"

#include <span>

#include "gpu/webgpu/Conversions.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu::webgpu {

Staging::Staging(WGPUDevice device, std::uint64_t bytes, std::size_t pitch, std::string_view label) : size(bytes), rowPitch(pitch) {
    WGPUBufferDescriptor descriptor = WGPU_BUFFER_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText(label);
    descriptor.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
    descriptor.size = size;
    buffer = wgpuDeviceCreateBuffer(device, &descriptor);
}

Staging::~Staging() {
    wgpuBufferDestroy(buffer);
    wgpuBufferRelease(buffer);
}

WGPUBuffer Staging::getBuffer() const noexcept {
    return buffer;
}

void Staging::submit(WGPUQueue queue, WGPUCommandEncoder encoder) {
    WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
    wgpuQueueSubmit(queue, 1, &commands);
    wgpuCommandBufferRelease(commands);
    wgpuCommandEncoderRelease(encoder);

    WGPUBufferMapCallbackInfo callback = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
    callback.mode = WGPUCallbackMode_AllowSpontaneous;
    callback.callback = &Staging::receiveMapping;
    callback.userdata1 = &state;
    wgpuBufferMapAsync(buffer, WGPUMapMode_Read, 0, static_cast<std::size_t>(size), callback);
}

void Staging::receiveMapping(WGPUMapAsyncStatus status, WGPUStringView, void* first, void*) {
    platform::BoundaryGuard::run(__func__, [&] { *static_cast<State*>(first) = status == WGPUMapAsyncStatus_Success ? State::Mapped : State::Failed; });
}

MappedReadback::Staging::Status Staging::map(MappedReadback::Mapping& mapping) {
    if (state == State::Mapping) {
        return Status::Copying;
    }

    if (state == State::Failed) {
        return Status::Failed;
    }

    const auto* mapped = static_cast<const std::byte*>(wgpuBufferGetConstMappedRange(buffer, 0, static_cast<std::size_t>(size)));
    mapping = {.bytes = std::span<const std::byte>(mapped, static_cast<std::size_t>(size)), .rowPitch = rowPitch};
    return Status::Mapped;
}

void Staging::unmap() noexcept {
    wgpuBufferUnmap(buffer);
}

} // namespace haylen::gpu::webgpu
