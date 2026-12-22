#pragma once

#include <volk.h>

#include "gpu/support/NativeCommands.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::test {

// Clears an image of the device of the test with `vkCmdClearColorImage` in the layout of transfer destinations, into the command buffer of the scope.
class VulkanNativeCommands final : public NativeCommands {
  public:
    explicit VulkanNativeCommands(const gpu::NativeHandles& handles);

    [[nodiscard]] std::uint32_t getClearState() const override;
    void clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) override;

  private:
    VolkDeviceTable vk{};
};

} // namespace haylen::test
