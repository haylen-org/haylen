#include "NativeDemoGpuFrames.hpp"

#include <CoreVideo/CoreVideo.h>

#include <cstring>
#include <memory>
#include <stdexcept>

namespace native_demo {

// Pixel buffers in BGRA8 over IOSurfaces that Metal samples, which the processor fills, as the Swift part of the plugin hands its frames over in the apps of Apple platforms. The system shares IOSurfaces with every GPU of the Mac, so the buffers need no adapter.
struct NativeDemoGpuFrames::Native {
    Native() = default;
    Native(const Native&) = delete;
    Native& operator=(const Native&) = delete;

    ~Native() {
        for (CVPixelBufferRef buffer : buffers) {
            if (buffer != nullptr) {
                CVPixelBufferRelease(buffer);
            }
        }
    }

    std::array<CVPixelBufferRef, kBuffers> buffers{};
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

std::uint32_t NativeDemoGpuFrames::getKind() const noexcept {
    return HAYLEN_PLATFORM_VIDEO_STREAM_BUFFER_KIND_PIXEL_BUFFER;
}

std::shared_ptr<NativeDemoGpuFrames::Native> NativeDemoGpuFrames::open(std::uint64_t, std::uint32_t width, std::uint32_t height) {
    auto made = std::make_shared<Native>();
    made->width = width;
    made->height = height;

    // An empty dictionary of IOSurface properties asks for a buffer over an IOSurface with the defaults of the system.
    using Held = std::unique_ptr<const void, decltype(&CFRelease)>;
    const Held surface(CFDictionaryCreate(nullptr, nullptr, nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks), &CFRelease);
    std::array<const void*, 2> keys{kCVPixelBufferIOSurfacePropertiesKey, kCVPixelBufferMetalCompatibilityKey};
    std::array<const void*, 2> values{surface.get(), kCFBooleanTrue};
    const Held attributes(CFDictionaryCreate(nullptr, keys.data(), values.data(), static_cast<CFIndex>(keys.size()), &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks), &CFRelease);
    for (CVPixelBufferRef& buffer : made->buffers) {
        if (CVPixelBufferCreate(nullptr, width, height, kCVPixelFormatType_32BGRA, static_cast<CFDictionaryRef>(attributes.get()), &buffer) != kCVReturnSuccess) {
            throw std::runtime_error("CoreVideo made no pixel buffer over an IOSurface for the video.");
        }
    }

    return made;
}

// The processor writes the rows into the locked buffer, whose writes are done once it unlocks, so the frame needs no fence.
void NativeDemoGpuFrames::fill(Native& native, std::size_t index, std::span<const std::uint8_t> pixels, HaylenPlatformVideoStreamGpuFrame& frame) {
    CVPixelBufferRef buffer = native.buffers[index];
    if (CVPixelBufferLockBaseAddress(buffer, 0) != kCVReturnSuccess) {
        throw std::runtime_error("CoreVideo locked no pixel buffer of the video.");
    }

    auto* mapped = static_cast<std::uint8_t*>(CVPixelBufferGetBaseAddress(buffer));
    const std::size_t stride = CVPixelBufferGetBytesPerRow(buffer);
    const std::size_t row = std::size_t{native.width} * 4;
    for (std::uint32_t line = 0; line < native.height; ++line) {
        std::memcpy(mapped + (std::size_t{line} * stride), pixels.data() + (std::size_t{line} * row), row);
    }

    CVPixelBufferUnlockBaseAddress(buffer, 0);
    frame.handle = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(buffer));
    frame.width = native.width;
    frame.height = native.height;
}

} // namespace native_demo
