#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include "gpu/support/NativeCommands.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::test {

// Clears an image of the device of the test through a render target view in a heap of its own, into the command list of the scope, in the state of render targets.
class Direct3D12NativeCommands final : public NativeCommands {
  public:
    explicit Direct3D12NativeCommands(const gpu::NativeHandles& handles);

    [[nodiscard]] std::uint32_t getClearState() const override;
    void clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) override;
    [[nodiscard]] bool takeGpu() override;

  private:
    Microsoft::WRL::ComPtr<ID3D12Device> device;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> views;
};

} // namespace haylen::test
