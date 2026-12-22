#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace haylen::tools::content {

// Writes the KTX2 file of a flat texture of half floats, red, green, blue and alpha in linear light with the primaries of sRGB, whose mip levels are each supercompressed with Zstandard, which the textures of the engine read on every device.
class KtxFileWriter final {
  public:
    // The levels hold four half floats for each pixel, from the largest level, whose size is the width and the height, down to the smallest, each level half the size of the one before it. Throws `std::invalid_argument` for levels that do not hold those pixels.
    [[nodiscard]] static std::vector<std::uint8_t> writeHalfFloats(int width, int height, std::span<const std::vector<std::uint16_t>> levels);

  private:
    // The Vulkan format of four half floats, `VK_FORMAT_R16G16B16A16_SFLOAT`, and the bytes of each of its channels.
    static constexpr std::uint32_t kRgba16Float = 97;
    static constexpr std::uint32_t kChannelBytes = 2;

    // The bytes of the data format descriptor: its total size, its basic block of 24 bytes and a sample of 16 bytes for each channel.
    static constexpr std::size_t kDescriptorBytes = 4 + 24 + 4 * 16;

    static constexpr int kZstandardLevel = 12;

    [[nodiscard]] static std::vector<std::uint8_t> describeFormat();
    [[nodiscard]] static std::vector<std::uint8_t> compress(std::span<const std::uint16_t> halves);
    static void appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value);
    static void appendLong(std::vector<std::uint8_t>& bytes, std::uint64_t value);
    static void putLong(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint64_t value);
};

} // namespace haylen::tools::content
