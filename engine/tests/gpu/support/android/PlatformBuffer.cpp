#include "gpu/support/PlatformBuffer.hpp"

#include <android/hardware_buffer.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>

namespace haylen::test {

class PlatformBuffer::Native final {
  public:
    Native() = default;
    Native(const Native&) = delete;
    Native& operator=(const Native&) = delete;

    ~Native() {
        if (buffer != nullptr) {
            AHardwareBuffer_release(buffer);
        }
    }

    AHardwareBuffer* buffer = nullptr;

    [[nodiscard]] static std::uint8_t toByte(float value) noexcept {
        return static_cast<std::uint8_t>(std::lround(value * 255.0F));
    }
};

// The buffer is one that the GPU samples and the CPU writes, as the buffers that a plugin draws or decodes into are.
PlatformBuffer::PlatformBuffer(const gpu::Device&, gpu::Device::ExternalFrame::Kind kind, int width, int height, math::Color color) : native(std::make_unique<Native>()), bufferKind(kind), bufferWidth(width), bufferHeight(height) {
    if (kind != gpu::Device::ExternalFrame::Kind::HardwareBuffer) {
        throw std::runtime_error("The GPU tests make only hardware buffers on Android.");
    }

    const AHardwareBuffer_Desc description{.width = static_cast<std::uint32_t>(width), .height = static_cast<std::uint32_t>(height), .layers = 1, .format = AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM, .usage = AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, .stride = 0, .rfu0 = 0, .rfu1 = 0};
    if (AHardwareBuffer_allocate(&description, &native->buffer) != 0) {
        throw std::runtime_error("Android made no hardware buffer for the test.");
    }

    void* address = nullptr;
    if (AHardwareBuffer_lock(native->buffer, AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, -1, nullptr, &address) != 0) {
        throw std::runtime_error("Android did not let the test write its hardware buffer.");
    }

    AHardwareBuffer_Desc locked{};
    AHardwareBuffer_describe(native->buffer, &locked);
    const std::array<std::uint8_t, 4> texel{Native::toByte(color.r), Native::toByte(color.g), Native::toByte(color.b), Native::toByte(color.a)};
    auto* rows = static_cast<std::uint8_t*>(address);
    const std::size_t stride = static_cast<std::size_t>(locked.stride) * texel.size();
    for (std::size_t row = 0; row < static_cast<std::size_t>(height); ++row) {
        for (std::size_t column = 0; column < static_cast<std::size_t>(width); ++column) {
            std::memcpy(rows + row * stride + column * texel.size(), texel.data(), texel.size());
        }
    }

    if (AHardwareBuffer_unlock(native->buffer, nullptr) != 0) {
        throw std::runtime_error("Android did not finish the writes of the hardware buffer of the test.");
    }
}

PlatformBuffer::~PlatformBuffer() = default;

// The frame holds a reference of the buffer, which its release lets go of, as a producer that hands its buffers to the engine does.
gpu::Device::ExternalFrame PlatformBuffer::makeFrame() {
    AHardwareBuffer* buffer = native->buffer;
    AHardwareBuffer_acquire(buffer);
    // clang-format off
    return {.kind = bufferKind, .handle = reinterpret_cast<std::uintptr_t>(buffer), .width = bufferWidth, .height = bufferHeight, .format = gpu::Device::ExternalFrame::Format::Rgba8, .release = [this, buffer]() {
        AHardwareBuffer_release(buffer);
        ++releases;
    }};
    // clang-format on
}

} // namespace haylen::test
