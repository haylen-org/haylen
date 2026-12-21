#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>

#include "gpu/MappedReadback.hpp"

namespace haylen::gpu::d3d12 {

// A copy into a buffer of a readback heap, which maps the buffer only once the fence passed the frame that copied it, so it never waits.
class Staging final : public MappedReadback::Staging {
  public:
    // The copy holds the bytes of the size, in rows that lie `pitch` bytes apart, once the fence reaches the value of its frame.
    Staging(Microsoft::WRL::ComPtr<ID3D12Resource> copy, Microsoft::WRL::ComPtr<ID3D12Fence> frames, std::uint64_t frameValue, std::size_t size, std::size_t pitch) noexcept;

    // A removed device reports every fence value as passed, and its buffers then refuse to map, so the copy fails.
    [[nodiscard]] Status map(MappedReadback::Mapping& mapping) override;
    void unmap() noexcept override;

  private:
    Microsoft::WRL::ComPtr<ID3D12Resource> buffer;
    Microsoft::WRL::ComPtr<ID3D12Fence> fence;
    std::uint64_t value = 0;
    std::size_t bytes = 0;
    std::size_t rowPitch = 0;
};

} // namespace haylen::gpu::d3d12
