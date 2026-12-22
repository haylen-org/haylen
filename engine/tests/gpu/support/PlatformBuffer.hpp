#pragma once

#include <memory>

#include "haylen/gpu/Device.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::test {

// A buffer of the platform that a GPU test fills with one color and hands a device as frames, a pixel buffer over an IOSurface in BGRA8 on Apple platforms, a hardware buffer in RGBA8 on Android and a shared texture of Direct3D 11 in RGBA8 with its shared fence on Windows and a linear DMA-BUF in RGBA8 that Vulkan exports on Linux, which counts the frames whose release the device ran.
class PlatformBuffer final {
  public:
    // Makes the buffer for the device that imports it, on its GPU. Throws `std::runtime_error` when the tests make no buffer of the kind for the device on this platform.
    PlatformBuffer(const gpu::Device& importer, gpu::Device::ExternalFrame::Kind kind, int width, int height, math::Color color);
    PlatformBuffer(const PlatformBuffer&) = delete;
    PlatformBuffer& operator=(const PlatformBuffer&) = delete;
    ~PlatformBuffer();

    // A frame of the whole buffer, which the buffer outlives.
    [[nodiscard]] gpu::Device::ExternalFrame makeFrame();

    [[nodiscard]] int getReleases() const noexcept {
        return releases;
    }

  private:
    class Native;

    std::unique_ptr<Native> native;
    gpu::Device::ExternalFrame::Kind bufferKind;
    int bufferWidth = 0;
    int bufferHeight = 0;
    int releases = 0;
};

} // namespace haylen::test
