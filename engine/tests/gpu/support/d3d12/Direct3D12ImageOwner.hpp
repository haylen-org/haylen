#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <cstdint>
#include <vector>

#include "gpu/support/ImageOwner.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::test {

// An `ID3D12Resource` on the device of the test in the state of render targets, as the images of the swapchains of OpenXR on Direct3D 12 are, which the test reads through a readback buffer that a command list of its own fills on the queue of the device.
class Direct3D12ImageOwner final : public ImageOwner {
  public:
    Direct3D12ImageOwner(const gpu::NativeHandles& handles, int width, int height);

    [[nodiscard]] gpu::Device::ExternalImage describe() const override;
    [[nodiscard]] std::vector<std::uint8_t> read() override;
    [[nodiscard]] ::testing::AssertionResult release() override;

  private:
    static constexpr DWORD kWaitMilliseconds = 10000;

    [[nodiscard]] D3D12_RESOURCE_BARRIER moveTexture(D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) const;
    void runAndWait(ID3D12GraphicsCommandList& list);

    static void check(HRESULT result, const char* message);

    Microsoft::WRL::ComPtr<ID3D12Device> device;
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue;
    Microsoft::WRL::ComPtr<ID3D12Resource> texture;
    int imageWidth = 0;
    int imageHeight = 0;
};

} // namespace haylen::test
