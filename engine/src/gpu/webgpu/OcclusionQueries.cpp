#include "gpu/webgpu/OcclusionQueries.hpp"

#include <span>

#include "gpu/webgpu/Conversions.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu::webgpu {

OcclusionQueries::OcclusionQueries(WGPUDevice device, int count) : results(count, kSlots) {
    WGPUQuerySetDescriptor queryDescriptor = WGPU_QUERY_SET_DESCRIPTOR_INIT;
    queryDescriptor.label = Conversions::toText("haylen-occlusion");
    queryDescriptor.type = WGPUQueryType_Occlusion;
    queryDescriptor.count = static_cast<std::uint32_t>(count);
    queries = wgpuDeviceCreateQuerySet(device, &queryDescriptor);

    WGPUBufferDescriptor resolvedDescriptor = WGPU_BUFFER_DESCRIPTOR_INIT;
    resolvedDescriptor.label = Conversions::toText("haylen-occlusion-resolve");
    resolvedDescriptor.usage = WGPUBufferUsage_QueryResolve | WGPUBufferUsage_CopySrc;
    resolvedDescriptor.size = getBytes();
    resolved = wgpuDeviceCreateBuffer(device, &resolvedDescriptor);

    WGPUBufferDescriptor readbackDescriptor = WGPU_BUFFER_DESCRIPTOR_INIT;
    readbackDescriptor.label = Conversions::toText("haylen-occlusion-readback");
    readbackDescriptor.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
    readbackDescriptor.size = getBytes();
    for (WGPUBuffer& readback : readbacks) {
        readback = wgpuDeviceCreateBuffer(device, &readbackDescriptor);
    }
}

OcclusionQueries::~OcclusionQueries() {
    for (WGPUBuffer readback : readbacks) {
        wgpuBufferDestroy(readback);
        wgpuBufferRelease(readback);
    }

    wgpuBufferDestroy(resolved);
    wgpuBufferRelease(resolved);
    wgpuQuerySetDestroy(queries);
    wgpuQuerySetRelease(queries);
}

void OcclusionQueries::receiveMapping(WGPUMapAsyncStatus status, WGPUStringView, void* first, void* second) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        auto& set = *static_cast<OcclusionQueries*>(first);
        set.states[reinterpret_cast<std::uintptr_t>(second)] = status == WGPUMapAsyncStatus_Success ? State::Mapped : State::Failed;
    });
    // clang-format on
}

void OcclusionQueries::run(int index) {
    if (states[current] == State::Free) {
        results.run(current, index);
    }
}

void OcclusionQueries::resolve(WGPUCommandEncoder encoder) noexcept {
    if (!isRecorded()) {
        return;
    }

    wgpuCommandEncoderResolveQuerySet(encoder, queries, 0, static_cast<std::uint32_t>(results.getCount()), resolved, 0);
    wgpuCommandEncoderCopyBufferToBuffer(encoder, resolved, 0, readbacks[current], 0, getBytes());
}

// The buffers take their turns only with the frames that run queries, so the one of the next frame always holds the oldest answers.
void OcclusionQueries::submitted() noexcept {
    if (!isRecorded()) {
        return;
    }

    states[current] = State::Mapping;
    WGPUBufferMapCallbackInfo callback = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
    callback.mode = WGPUCallbackMode_AllowSpontaneous;
    callback.callback = &OcclusionQueries::receiveMapping;
    callback.userdata1 = this;
    callback.userdata2 = reinterpret_cast<void*>(static_cast<std::uintptr_t>(current));
    wgpuBufferMapAsync(readbacks[current], WGPUMapMode_Read, 0, getBytes(), callback);
    current = (current + 1) % kSlots;
}

void OcclusionQueries::collect() {
    for (std::size_t step = 0; step < kSlots; ++step) {
        const std::size_t slot = (current + step) % kSlots;
        if (states[slot] == State::Failed) {
            results.drop(slot);
            states[slot] = State::Free;
        }

        if (states[slot] != State::Mapped) {
            continue;
        }

        const std::span<const std::uint64_t> samples(static_cast<const std::uint64_t*>(wgpuBufferGetConstMappedRange(readbacks[slot], 0, getBytes())), static_cast<std::size_t>(results.getCount()));
        results.collect(slot, [samples](std::uint32_t index) { return std::optional<bool>(samples[index] != 0); });
        wgpuBufferUnmap(readbacks[slot]);
        states[slot] = State::Free;
    }
}

} // namespace haylen::gpu::webgpu
