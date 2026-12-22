#pragma once

#include "gpu/support/NativeCommands.hpp"

namespace haylen::test {

// Clears an image of the device of the test through a render pass of its own that clears the texture as it loads, in the command encoder of the scope.
class WebGpuNativeCommands final : public NativeCommands {
  public:
    [[nodiscard]] std::uint32_t getClearState() const override;
    void clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) override;
};

} // namespace haylen::test
