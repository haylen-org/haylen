#include "gpu/android/FrameBuffers.hpp"

#include <format>
#include <stdexcept>

#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

std::optional<FrameFormat> FrameBuffers::getFormat(std::uint32_t bufferFormat) noexcept {
    switch (bufferFormat) {
    case AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM:
        return FrameFormat::Rgba8;
    case AHARDWAREBUFFER_FORMAT_Y8Cb8Cr8_420:
        return FrameFormat::Nv12;
    case AHARDWAREBUFFER_FORMAT_YCbCr_P010:
        return FrameFormat::P010;
    default:
        return isDriverVideo(bufferFormat) ? std::optional(FrameFormat::Nv12) : std::nullopt;
    }
}

void FrameBuffers::check(const AHardwareBuffer* buffer, int width, int height, FrameFormat format) {
    AHardwareBuffer_Desc held{};
    AHardwareBuffer_describe(buffer, &held);
    if (held.width != static_cast<std::uint32_t>(width) || held.height != static_cast<std::uint32_t>(height) || held.layers != 1) {
        throw std::runtime_error(std::format("A video frame of {} by {} pixels came in a hardware buffer of {} by {} pixels and {} layers. Push the frame with the size of its buffer, which holds one layer.", width, height, held.width, held.height, held.layers));
    }

    if ((held.usage & AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE) == 0) {
        throw std::runtime_error("The GPU does not sample the hardware buffer of a video frame. Make the buffers of the frames with the usage \"USAGE_GPU_SAMPLED_IMAGE\", or push the pixels of the frame instead.");
    }

    const bool driverVideo = isDriverVideo(held.format) && Device::ExternalFrame::isVideo(format);
    if (!driverVideo && getFormat(held.format) != format) {
        throw std::runtime_error(std::format("A video frame of the format \"{}\" came in a hardware buffer of the format {} of Android, which holds no such frame. Push the frame with the format of its buffer, or its pixels.", core::EnumNames<FrameFormat>::name(format), held.format));
    }
}

bool FrameBuffers::isDriverVideo(std::uint32_t bufferFormat) noexcept {
    return bufferFormat == kPrivate || bufferFormat == kNv21 || bufferFormat >= kFirstVendorFormat;
}

} // namespace haylen::gpu
