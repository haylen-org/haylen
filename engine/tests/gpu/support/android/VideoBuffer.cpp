#include "gpu/support/android/VideoBuffer.hpp"

#include <cstddef>
#include <utility>

namespace haylen::test {

// The lock of the planes came with Android 10, after the oldest version the engine runs on, so the tests link it weakly.
std::unique_ptr<VideoBuffer> VideoBuffer::make(int width, int height, std::uint64_t usage, Texel texel) {
    if (__builtin_available(android 29, *)) {
        const AHardwareBuffer_Desc description{.width = static_cast<std::uint32_t>(width), .height = static_cast<std::uint32_t>(height), .layers = 1, .format = AHARDWAREBUFFER_FORMAT_Y8Cb8Cr8_420, .usage = usage | AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, .stride = 0, .rfu0 = 0, .rfu1 = 0};
        AHardwareBuffer* allocated = nullptr;
        if (AHardwareBuffer_allocate(&description, &allocated) != 0) {
            return nullptr;
        }

        std::unique_ptr<VideoBuffer> made(new VideoBuffer(allocated, width, height));
        AHardwareBuffer_Planes planes{};
        if (AHardwareBuffer_lockPlanes(allocated, AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, -1, nullptr, &planes) != 0) {
            return nullptr;
        }

        const bool written = planes.planeCount == 3;
        if (written) {
            fill(planes.planes[0], width, height, texel.luma);
            fill(planes.planes[1], width / 2, height / 2, texel.blue);
            fill(planes.planes[2], width / 2, height / 2, texel.red);
        }

        const bool finished = AHardwareBuffer_unlock(allocated, nullptr) == 0;
        return written && finished ? std::move(made) : nullptr;
    }

    return nullptr;
}

VideoBuffer::~VideoBuffer() {
    AHardwareBuffer_release(buffer);
}

// The frame holds a reference of the buffer, which its release lets go of, as a producer that hands its buffers to the engine does.
gpu::Device::ExternalFrame VideoBuffer::makeFrame(gpu::ColorMatrix matrix, gpu::ColorRange range) {
    AHardwareBuffer_acquire(buffer);
    // clang-format off
    return {.kind = gpu::FrameKind::HardwareBuffer, .handle = reinterpret_cast<std::uintptr_t>(buffer), .width = bufferWidth, .height = bufferHeight, .format = gpu::FrameFormat::Nv12, .matrix = matrix, .range = range, .release = [count = releases, held = buffer]() {
        AHardwareBuffer_release(held);
        ++*count;
    }};
    // clang-format on
}

void VideoBuffer::fill(const AHardwareBuffer_Plane& plane, int width, int height, std::uint8_t value) noexcept {
    auto* bytes = static_cast<std::uint8_t*>(plane.data);
    for (std::size_t row = 0; row < static_cast<std::size_t>(height); ++row) {
        for (std::size_t column = 0; column < static_cast<std::size_t>(width); ++column) {
            bytes[row * plane.rowStride + column * plane.pixelStride] = value;
        }
    }
}

} // namespace haylen::test
