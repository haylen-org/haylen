#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <vector>

#include "gpu/support/ImageOwner.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::test {

// An `ID3D11Texture2D` on the device of the test, as the images of the swapchains of OpenXR on Direct3D 11 are, which the test reads through a staging texture in the immediate context of the device.
class Direct3D11ImageOwner final : public ImageOwner {
  public:
    Direct3D11ImageOwner(const gpu::NativeHandles& handles, int width, int height);

    [[nodiscard]] gpu::Device::ExternalImage describe() const override;
    [[nodiscard]] std::vector<std::uint8_t> read() override;
    [[nodiscard]] ::testing::AssertionResult release() override;

  private:
    static void check(HRESULT result, const char* message);

    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    int imageWidth = 0;
    int imageHeight = 0;
};

} // namespace haylen::test
