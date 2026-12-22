#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include "gpu/support/NativeCommands.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::test {

// Clears an image of the device of the test through a render target view of its own, in the context of the device that the scope hands over.
class Direct3D11NativeCommands final : public NativeCommands {
  public:
    explicit Direct3D11NativeCommands(const gpu::NativeHandles& handles);

    [[nodiscard]] std::uint32_t getClearState() const override;
    void clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) override;

  private:
    Microsoft::WRL::ComPtr<ID3D11Device> device;
};

} // namespace haylen::test
