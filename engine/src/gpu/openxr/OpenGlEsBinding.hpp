#pragma once

#include "gpu/openxr/Binding.hpp"

namespace haylen::gpu::openxr {

// Binds the OpenGL ES context of EGL of the activity through `XR_KHR_opengl_es_enable` on Android.
class OpenGlEsBinding final : public Binding {
  public:
    [[nodiscard]] Api getApi() const noexcept override;
    [[nodiscard]] const char* getExtension() const noexcept override;
    [[nodiscard]] DeviceRequirements require(XrInstance instance, XrSystemId system) override;
    [[nodiscard]] XrSession createSession(XrInstance instance, XrSystemId system, const NativeHandles& handles, const void* next) override;
    [[nodiscard]] std::int64_t toFormat(Device::PixelFormat format) const noexcept override;
    [[nodiscard]] std::vector<std::uint64_t> readImages(XrSwapchain swapchain) override;
};

} // namespace haylen::gpu::openxr
