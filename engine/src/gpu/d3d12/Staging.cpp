#include "gpu/d3d12/Staging.hpp"

#include <limits>
#include <span>
#include <utility>

namespace haylen::gpu::d3d12 {

Staging::Staging(Microsoft::WRL::ComPtr<ID3D12Resource> copy, Microsoft::WRL::ComPtr<ID3D12Fence> frames, std::uint64_t frameValue, std::size_t size, std::size_t pitch) noexcept : buffer(std::move(copy)), fence(std::move(frames)), value(frameValue), bytes(size), rowPitch(pitch) {}

// A removed device passes every value of its fences at once, whether the GPU finished the copy or not, so the copy fails instead of handing over bytes that the GPU never wrote.
MappedReadback::Staging::Status Staging::map(MappedReadback::Mapping& mapping) {
    const UINT64 completed = fence->GetCompletedValue();
    if (completed == std::numeric_limits<UINT64>::max()) {
        return Status::Failed;
    }

    if (completed < value) {
        return Status::Copying;
    }

    const D3D12_RANGE range{.Begin = 0, .End = static_cast<SIZE_T>(bytes)};
    void* mapped = nullptr;
    if (FAILED(buffer->Map(0, &range, &mapped))) {
        return Status::Failed;
    }

    mapping = {.bytes = std::span<const std::byte>(static_cast<const std::byte*>(mapped), bytes), .rowPitch = rowPitch};
    return Status::Mapped;
}

void Staging::unmap() noexcept {
    const D3D12_RANGE nothing{.Begin = 0, .End = 0};
    buffer->Unmap(0, &nothing);
}

} // namespace haylen::gpu::d3d12
