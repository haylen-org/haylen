#pragma once

#include "gpu/openxr/Binding.hpp"

namespace haylen::gpu::openxr {

// Binds the OpenGL context of the window through `XR_KHR_opengl_enable`: a context of WGL on Windows and a context of GLX on X11 on Linux, while a window of Wayland, whose context runs on EGL, has no binding of the extension.
class OpenGlBinding final : public Binding {
  public:
    [[nodiscard]] Api getApi() const noexcept override;
    [[nodiscard]] const char* getExtension() const noexcept override;
    [[nodiscard]] DeviceRequirements require(XrInstance instance, XrSystemId system) override;
    [[nodiscard]] XrSession createSession(XrInstance instance, XrSystemId system, const NativeHandles& handles, const void* next) override;
    [[nodiscard]] std::int64_t toFormat(Device::PixelFormat format) const noexcept override;
    [[nodiscard]] std::vector<std::uint64_t> readImages(XrSwapchain swapchain) override;
};

} // namespace haylen::gpu::openxr
