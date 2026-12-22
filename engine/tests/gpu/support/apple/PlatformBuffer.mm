#include "gpu/support/PlatformBuffer.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>

#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>

namespace haylen::test {

class PlatformBuffer::Native final {
  public:
    Native() = default;
    Native(const Native&) = delete;
    Native& operator=(const Native&) = delete;

    ~Native() {
        if (buffer != nullptr) {
            CVPixelBufferRelease(buffer);
        }
    }

    CVPixelBufferRef buffer = nullptr;

    [[nodiscard]] static std::uint8_t toByte(float value) noexcept {
        return static_cast<std::uint8_t>(std::lround(value * 255.0F));
    }
};

// The buffer lives over an IOSurface that Metal reads, as the buffers of a camera do.
PlatformBuffer::PlatformBuffer(const gpu::Device&, gpu::Device::ExternalFrame::Kind kind, int width, int height, math::Color color) : native(std::make_unique<Native>()), bufferKind(kind), bufferWidth(width), bufferHeight(height) {
    if (kind != gpu::Device::ExternalFrame::Kind::PixelBuffer) {
        throw std::runtime_error("The GPU tests make only pixel buffers on Apple platforms.");
    }

    NSDictionary* attributes = @{(__bridge NSString*)kCVPixelBufferIOSurfacePropertiesKey : @{}, (__bridge NSString*)kCVPixelBufferMetalCompatibilityKey : @YES};
    const CVReturn made = CVPixelBufferCreate(kCFAllocatorDefault, static_cast<std::size_t>(width), static_cast<std::size_t>(height), kCVPixelFormatType_32BGRA, (__bridge CFDictionaryRef)attributes, &native->buffer);
    if (made != kCVReturnSuccess) {
        throw std::runtime_error("Core Video made no pixel buffer for the test.");
    }

    const std::array<std::uint8_t, 4> texel{Native::toByte(color.b), Native::toByte(color.g), Native::toByte(color.r), Native::toByte(color.a)};
    CVPixelBufferLockBaseAddress(native->buffer, 0);
    auto* rows = static_cast<std::uint8_t*>(CVPixelBufferGetBaseAddress(native->buffer));
    const std::size_t stride = CVPixelBufferGetBytesPerRow(native->buffer);
    for (std::size_t row = 0; row < static_cast<std::size_t>(height); ++row) {
        for (std::size_t column = 0; column < static_cast<std::size_t>(width); ++column) {
            std::memcpy(rows + row * stride + column * texel.size(), texel.data(), texel.size());
        }
    }

    CVPixelBufferUnlockBaseAddress(native->buffer, 0);
}

PlatformBuffer::~PlatformBuffer() = default;

gpu::Device::ExternalFrame PlatformBuffer::makeFrame() {
    CVPixelBufferRef buffer = CVPixelBufferRetain(native->buffer);
    // clang-format off
    return {.kind = bufferKind, .handle = reinterpret_cast<std::uintptr_t>(buffer), .width = bufferWidth, .height = bufferHeight, .format = gpu::Device::ExternalFrame::Format::Bgra8, .release = [this, buffer]() {
        CVPixelBufferRelease(buffer);
        ++releases;
    }};
    // clang-format on
}

} // namespace haylen::test
