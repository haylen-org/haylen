#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <cstddef>

#include "gpu/FrameArena.hpp"

namespace haylen::gpu::d3d12 {

// Makes the chunks of a frame arena as buffers of upload heaps that stay mapped.
class UploadMemory final {
  public:
    struct Memory {
        Microsoft::WRL::ComPtr<ID3D12Resource> resource{};
        std::byte* data = nullptr;
        D3D12_GPU_VIRTUAL_ADDRESS address = 0;
    };

    using Arena = FrameArena<UploadMemory>;

    explicit UploadMemory(ID3D12Device& owner) noexcept : device(owner) {}

    [[nodiscard]] Memory make(std::size_t size);

    void release(Memory& memory) noexcept {
        memory.resource.Reset();
    }

    [[nodiscard]] static std::byte* getData(const Memory& memory) noexcept {
        return memory.data;
    }

  private:
    ID3D12Device& device;
};

} // namespace haylen::gpu::d3d12
