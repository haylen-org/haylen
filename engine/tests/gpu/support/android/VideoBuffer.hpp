#pragma once

#include <android/hardware_buffer.h>

#include <cstdint>
#include <memory>

#include "haylen/gpu/Device.hpp"

namespace haylen::test {

// A hardware buffer of Android whose video of 8 bits holds one luma and one pair of chroma, as a frame of a camera does, which counts the frames whose release the device ran.
class VideoBuffer final {
  public:
    // The values of every pixel of the video.
    struct Texel {
        std::uint8_t luma = 0;
        std::uint8_t blue = 0;
        std::uint8_t red = 0;
    };

    // Makes a buffer with the usage besides the writes of the CPU, or nothing on a device whose system lets no program write the planes of a buffer of video.
    [[nodiscard]] static std::unique_ptr<VideoBuffer> make(int width, int height, std::uint64_t usage, Texel texel);

    VideoBuffer(const VideoBuffer&) = delete;
    VideoBuffer& operator=(const VideoBuffer&) = delete;
    ~VideoBuffer();

    // A frame of the whole buffer, whose producer knows the colors or leaves them unknown and whose release a device may run after the buffer is gone.
    [[nodiscard]] gpu::Device::ExternalFrame makeFrame(gpu::ColorMatrix matrix, gpu::ColorRange range);

    [[nodiscard]] int getReleases() const noexcept {
        return *releases;
    }

  private:
    VideoBuffer(AHardwareBuffer* owned, int width, int height) noexcept : buffer(owned), bufferWidth(width), bufferHeight(height) {}

    static void fill(const AHardwareBuffer_Plane& plane, int width, int height, std::uint8_t value) noexcept;

    AHardwareBuffer* buffer;
    int bufferWidth;
    int bufferHeight;
    std::shared_ptr<int> releases = std::make_shared<int>(0);
};

} // namespace haylen::test
