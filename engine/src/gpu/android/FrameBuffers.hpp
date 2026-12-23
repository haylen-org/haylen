#pragma once

#include <android/hardware_buffer.h>

#include <cstdint>
#include <optional>

#include "haylen/gpu/FrameFormat.hpp"

namespace haylen::gpu {

// The hardware buffers of Android that hold the frames of producers, such as the images of a camera or of a decoder, which the devices of Vulkan and OpenGL ES import by the same rules. Android names the formats of colors and of plain video, while the video of a camera or of a decoder often lies in a layout that only the driver of the GPU knows, which the driver samples as video too.
class FrameBuffers final {
  public:
    FrameBuffers() = delete;

    // The format of the frames in a buffer of the format of Android, where a layout of the driver holds video of 8 bits, or nothing for a format that holds no frame.
    [[nodiscard]] static std::optional<FrameFormat> getFormat(std::uint32_t bufferFormat) noexcept;

    // Throws `std::runtime_error` for a buffer of another size or of several layers, one that the GPU does not sample or one whose format holds no frame of the format.
    static void check(const AHardwareBuffer* buffer, int width, int height, FrameFormat format);

  private:
    // The formats `PRIVATE`, whose layout the driver picks, and `NV21`, the video of older cameras, of `ImageFormat` of Android, which the NDK does not name.
    static constexpr std::uint32_t kPrivate = 0x22;
    static constexpr std::uint32_t kNv21 = 0x11;

    // Android numbers its formats of pixels below this one, and the vendors of GPUs and the codes of four characters of video take the numbers from it on.
    static constexpr std::uint32_t kFirstVendorFormat = 0x100;

    [[nodiscard]] static bool isDriverVideo(std::uint32_t bufferFormat) noexcept;
};

} // namespace haylen::gpu
