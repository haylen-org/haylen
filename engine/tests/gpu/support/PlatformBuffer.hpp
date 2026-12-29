#pragma once

#include <memory>

#include "haylen/gpu/Device.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::test {

// A buffer of the platform that a GPU test fills with one color and hands a device as frames, a pixel buffer over an IOSurface in BGRA8, or that IOSurface, on Apple platforms, a hardware buffer in RGBA8 on Android and a shared texture of Direct3D 11 in RGBA8 with its shared fence on Windows and a linear DMA-BUF in RGBA8 that Vulkan exports on Linux, which counts the frames whose release the device ran.
class PlatformBuffer final {
  public:
    // Makes the buffer for the device that imports it, on its GPU. Throws `std::runtime_error` when the tests make no buffer of the kind for the device on this platform.
    PlatformBuffer(const gpu::Device& importer, gpu::FrameKind kind, int width, int height, math::Color color);
    PlatformBuffer(const PlatformBuffer&) = delete;
    PlatformBuffer& operator=(const PlatformBuffer&) = delete;
    ~PlatformBuffer();

    // A frame of the whole buffer, whose release a device may run after the buffer is gone, such as once a test failed before its device let go of the frame.
    [[nodiscard]] gpu::Device::ExternalFrame makeFrame();

    [[nodiscard]] int getReleases() const noexcept {
        return *releases;
    }

  private:
    class Native;

    std::unique_ptr<Native> native;
    gpu::FrameKind bufferKind;
    int bufferWidth = 0;
    int bufferHeight = 0;
    std::shared_ptr<int> releases = std::make_shared<int>(0);
};

} // namespace haylen::test
