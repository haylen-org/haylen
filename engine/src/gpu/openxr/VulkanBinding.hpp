#pragma once

#include "gpu/openxr/Binding.hpp"

namespace haylen::gpu::openxr {

// Binds the Vulkan device through `XR_KHR_vulkan_enable2`, whose runtime makes the instance and the device of Vulkan with the extensions that it needs and picks the GPU that its headset is on, and reads the maps of density that foveate its swapchains through `XR_FB_foveation_vulkan`.
class VulkanBinding final : public Binding {
  public:
    [[nodiscard]] Api getApi() const noexcept override;
    [[nodiscard]] const char* getExtension() const noexcept override;
    [[nodiscard]] DeviceRequirements require(XrInstance instance, XrSystemId system) override;
    [[nodiscard]] XrSession createSession(XrInstance instance, XrSystemId system, const NativeHandles& handles, const void* next) override;
    [[nodiscard]] std::int64_t toFormat(Device::PixelFormat format) const noexcept override;
    [[nodiscard]] std::vector<std::uint64_t> readImages(XrSwapchain swapchain) override;
    [[nodiscard]] const char* getFoveationExtension() const noexcept override;
    [[nodiscard]] std::vector<std::uint64_t> readFoveation(XrSwapchain swapchain) override;
};

} // namespace haylen::gpu::openxr
