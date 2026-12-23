#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace haylen::tools::model {

// Writes the KTX2 file of a flat texture in a format of the GPU, whose mip levels are each supercompressed with Zstandard, which the textures of the engine read on every device: 8 bits for each channel, half floats of linear light, BC6H, BC7 or a block size of ASTC, each with the data format descriptor of its format.
class KtxFileWriter final {
  public:
    // How the values of a format hold their color, which its data format descriptor tells.
    enum class Kind : std::uint8_t {
        Rgba8,
        Rgba16Float,
        Bc6h,
        Bc7,
        Astc,
        AstcHdr,
    };

    // A format of the GPU: its Vulkan format, the pixels of each of its blocks, the bytes of a block and whether its colors are in sRGB.
    struct Format {
        std::uint32_t vulkanFormat = 0;
        Kind kind = Kind::Rgba8;
        int blockWidth = 1;
        int blockHeight = 1;
        std::uint32_t blockBytes = 4;
        bool srgb = false;

        [[nodiscard]] static Format rgba8(bool srgb) noexcept;
        [[nodiscard]] static Format rgba16Float() noexcept;
        [[nodiscard]] static Format bc6h() noexcept;
        [[nodiscard]] static Format bc7(bool srgb) noexcept;
        // Throws `std::invalid_argument` for a block size that ASTC does not have.
        [[nodiscard]] static Format astc(int width, int height, bool srgb, bool hdr);
    };

    // The levels hold the blocks of the format from the largest level, whose size is the width and the height, down to the smallest, each level half the size of the one before it, with the blocks of each level covering it in rows from the top. Throws `std::invalid_argument` for levels that do not hold those blocks.
    [[nodiscard]] static std::vector<std::uint8_t> write(const Format& format, int width, int height, std::span<const std::vector<std::uint8_t>> levels);

    // The bytes of the blocks that cover one level.
    [[nodiscard]] static std::size_t getLevelBytes(const Format& format, int width, int height) noexcept;

  private:
    // The block sizes of ASTC in the order of their Vulkan formats.
    static constexpr std::array<std::array<int, 2>, 14> kAstcBlocks{{{4, 4}, {5, 4}, {5, 5}, {6, 5}, {6, 6}, {8, 5}, {8, 6}, {8, 8}, {10, 5}, {10, 6}, {10, 8}, {10, 10}, {12, 10}, {12, 12}}};

    static constexpr int kZstandardLevel = 12;

    [[nodiscard]] static std::vector<std::uint8_t> describeFormat(const Format& format);
    [[nodiscard]] static std::vector<std::uint8_t> compress(std::span<const std::uint8_t> plain);
    static void appendSample(std::vector<std::uint8_t>& bytes, std::uint32_t bitOffset, std::uint32_t bitLength, std::uint32_t channel, std::uint32_t lower, std::uint32_t upper);
    static void appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value);
    static void appendLong(std::vector<std::uint8_t>& bytes, std::uint64_t value);
    static void putLong(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint64_t value);
};

} // namespace haylen::tools::model
