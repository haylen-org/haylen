#pragma once

#include "gpu/openxr/Binding.hpp"

namespace haylen::gpu::openxr {

// Binds the Direct3D 12 device and its queue through `XR_KHR_D3D12_enable`, on the adapter of the headset and at the feature level that the runtime needs.
class Direct3D12Binding final : public Binding {
  public:
    [[nodiscard]] Api getApi() const noexcept override;
    [[nodiscard]] const char* getExtension() const noexcept override;
    [[nodiscard]] DeviceRequirements require(XrInstance instance, XrSystemId system) override;
    [[nodiscard]] XrSession createSession(XrInstance instance, XrSystemId system, const NativeHandles& handles, const void* next) override;
    [[nodiscard]] std::int64_t toFormat(Device::PixelFormat format) const noexcept override;
    [[nodiscard]] std::vector<std::uint64_t> readImages(XrSwapchain swapchain) override;
};

} // namespace haylen::gpu::openxr
