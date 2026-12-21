#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// Turns the rows that the readback of every device copies out of a render target into the pixels that `Device::Readback` hands over in the layout that the read names, red, green, blue and alpha in that order: four bytes, where floating point channels clamp to the range of a byte, or four floats of 32 bits, which keep each channel as the format stores it, not a number included. A channel the format lacks reads as a sampler reads it, zero for color and one for alpha.
class PixelConverter final {
  public:
    [[nodiscard]] static std::size_t getPixelBytes(Device::ReadbackLayout layout) noexcept;
    static void convertRow(Device::PixelFormat format, Device::ReadbackLayout layout, std::span<const std::byte> row, std::span<std::uint8_t> pixels) noexcept;

    // Converts the rows of an image of the size, top row first, which lie `rowPitch` bytes apart in the copy, into pixels that follow each other without padding.
    static void convertImage(Device::PixelFormat format, Device::ReadbackLayout layout, int width, int height, std::span<const std::byte> rows, std::size_t rowPitch, std::span<std::uint8_t> pixels) noexcept;

  private:
    using Channels = std::array<float, 4>;

    [[nodiscard]] static Channels read(Device::PixelFormat format, const std::byte* pixel) noexcept;
    [[nodiscard]] static float readHalf(const std::byte* bytes) noexcept;
    [[nodiscard]] static float readFloat(const std::byte* bytes) noexcept;
    [[nodiscard]] static float readSmallFloat(std::uint32_t bits, int fractionBits) noexcept;
    [[nodiscard]] static std::uint8_t toByte(float value) noexcept;
};

} // namespace haylen::gpu
