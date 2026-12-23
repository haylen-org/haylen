#include "model/KtxFileWriter.hpp"

#include <zstd.h>

#include <algorithm>
#include <format>
#include <stdexcept>

#include "graphics/KtxTexture.hpp"

namespace haylen::tools::model {

KtxFileWriter::Format KtxFileWriter::Format::rgba8(bool srgb) noexcept {
    return {.vulkanFormat = srgb ? 43U : 37U, .kind = Kind::Rgba8, .blockBytes = 4, .srgb = srgb};
}

KtxFileWriter::Format KtxFileWriter::Format::rgba16Float() noexcept {
    return {.vulkanFormat = 97, .kind = Kind::Rgba16Float, .blockBytes = 8};
}

KtxFileWriter::Format KtxFileWriter::Format::bc6h() noexcept {
    return {.vulkanFormat = 143, .kind = Kind::Bc6h, .blockWidth = 4, .blockHeight = 4, .blockBytes = 16};
}

KtxFileWriter::Format KtxFileWriter::Format::bc7(bool srgb) noexcept {
    return {.vulkanFormat = srgb ? 146U : 145U, .kind = Kind::Bc7, .blockWidth = 4, .blockHeight = 4, .blockBytes = 16, .srgb = srgb};
}

// The Vulkan formats of ASTC follow the block sizes, the formats of 8 bits each with its sRGB form after it and the formats of half floats from their own start.
KtxFileWriter::Format KtxFileWriter::Format::astc(int width, int height, bool srgb, bool hdr) {
    static constexpr std::uint32_t kFirstLdr = 157;
    static constexpr std::uint32_t kFirstHdr = 1000066000;

    const auto found = std::ranges::find(kAstcBlocks, std::array{width, height});
    if (found == kAstcBlocks.end()) {
        throw std::invalid_argument(std::format("ASTC has no blocks of {} by {} pixels.", width, height));
    }

    const auto index = static_cast<std::uint32_t>(found - kAstcBlocks.begin());
    const std::uint32_t vulkanFormat = hdr ? kFirstHdr + index : kFirstLdr + index * 2U + (srgb ? 1U : 0U);
    return {.vulkanFormat = vulkanFormat, .kind = hdr ? Kind::AstcHdr : Kind::Astc, .blockWidth = width, .blockHeight = height, .blockBytes = 16, .srgb = srgb && !hdr};
}

std::size_t KtxFileWriter::getLevelBytes(const Format& format, int width, int height) noexcept {
    const auto columns = static_cast<std::size_t>((width + format.blockWidth - 1) / format.blockWidth);
    const auto rows = static_cast<std::size_t>((height + format.blockHeight - 1) / format.blockHeight);
    return columns * rows * format.blockBytes;
}

// The file holds the identifier and the header, the level index with the largest level first, the data format descriptor and the levels with the smallest first, as KTX2 lays them out, without the alignment that a supercompressed file leaves out.
std::vector<std::uint8_t> KtxFileWriter::write(const Format& format, int width, int height, std::span<const std::vector<std::uint8_t>> levels) {
    if (width < 1 || height < 1 || levels.empty()) {
        throw std::invalid_argument("A KTX2 texture needs a size of at least one pixel and at least one level.");
    }

    std::vector<std::vector<std::uint8_t>> compressed;
    compressed.reserve(levels.size());
    for (std::size_t level = 0; level < levels.size(); ++level) {
        const int columns = std::max(1, width >> level);
        const int rows = std::max(1, height >> level);
        if (levels[level].size() != getLevelBytes(format, columns, rows)) {
            throw std::invalid_argument(std::format("The level {} of a KTX2 texture of {} by {} pixels needs the blocks of {} by {} pixels.", level, width, height, columns, rows));
        }

        compressed.push_back(compress(levels[level]));
    }

    const std::vector<std::uint8_t> descriptor = describeFormat(format);
    const std::size_t descriptorOffset = graphics::KtxTexture::kHeaderBytes + levels.size() * graphics::KtxTexture::kLevelIndexBytes;
    const std::uint32_t typeSize = format.kind == Kind::Rgba16Float ? 2U : 1U;

    std::vector<std::uint8_t> bytes(graphics::KtxTexture::kIdentifier.begin(), graphics::KtxTexture::kIdentifier.end());
    appendWord(bytes, format.vulkanFormat);
    appendWord(bytes, typeSize);
    appendWord(bytes, static_cast<std::uint32_t>(width));
    appendWord(bytes, static_cast<std::uint32_t>(height));
    appendWord(bytes, 0);
    appendWord(bytes, 0);
    appendWord(bytes, 1);
    appendWord(bytes, static_cast<std::uint32_t>(levels.size()));
    appendWord(bytes, graphics::KtxTexture::kZstandard);
    appendWord(bytes, static_cast<std::uint32_t>(descriptorOffset));
    appendWord(bytes, static_cast<std::uint32_t>(descriptor.size()));
    appendWord(bytes, 0);
    appendWord(bytes, 0);
    appendLong(bytes, 0);
    appendLong(bytes, 0);

    bytes.resize(descriptorOffset);
    bytes.insert(bytes.end(), descriptor.begin(), descriptor.end());

    // Each entry of the level index names where its level lies, its compressed length and the length of its blocks.
    for (std::size_t level = levels.size(); level-- > 0;) {
        const std::size_t entry = graphics::KtxTexture::kHeaderBytes + level * graphics::KtxTexture::kLevelIndexBytes;
        putLong(bytes, entry, bytes.size());
        putLong(bytes, entry + 8, compressed[level].size());
        putLong(bytes, entry + 16, levels[level].size());
        bytes.insert(bytes.end(), compressed[level].begin(), compressed[level].end());
    }

    return bytes;
}

// The basic block names the color model of the format with the primaries of BT.709, the primaries of sRGB, the transfer of sRGB or of linear values, the pixels of a block and a sample for each channel, or one sample of the whole block for a compressed format, whose planes a supercompressed file leaves unsized.
std::vector<std::uint8_t> KtxFileWriter::describeFormat(const Format& format) {
    static constexpr std::uint32_t kVersion = 2;
    static constexpr std::uint32_t kPrimariesBt709 = 1;
    static constexpr std::uint32_t kTransferLinear = 1;
    static constexpr std::uint32_t kTransferSrgb = 2;
    static constexpr std::uint32_t kLinear = 0x10;
    static constexpr std::uint32_t kSigned = 0x40;
    static constexpr std::uint32_t kFloat = 0x80;
    static constexpr std::uint32_t kAlpha = 15;
    static constexpr std::uint32_t kMinusOne = 0xBF800000;
    static constexpr std::uint32_t kOne = 0x3F800000;
    static constexpr std::uint32_t kWhole = 0xFFFFFFFF;

    std::uint32_t colorModel = 1;
    std::vector<std::uint8_t> samples;
    switch (format.kind) {
    case Kind::Rgba8:
        for (std::uint32_t channel = 0; channel < 4; ++channel) {
            const std::uint32_t id = channel == 3 ? kAlpha | (format.srgb ? kLinear : 0U) : channel;
            appendSample(samples, channel * 8U, 8, id, 0, 255);
        }
        break;
    case Kind::Rgba16Float:
        for (std::uint32_t channel = 0; channel < 4; ++channel) {
            appendSample(samples, channel * 16U, 16, (channel == 3 ? kAlpha : channel) | kSigned | kFloat, kMinusOne, kOne);
        }
        break;
    case Kind::Bc6h:
        colorModel = 133;
        appendSample(samples, 0, 128, kFloat, 0, kOne);
        break;
    case Kind::Bc7:
        colorModel = 134;
        appendSample(samples, 0, 128, 0, 0, kWhole);
        break;
    case Kind::Astc:
        colorModel = 162;
        appendSample(samples, 0, 128, 0, 0, kWhole);
        break;
    case Kind::AstcHdr:
        colorModel = 162;
        appendSample(samples, 0, 128, kSigned | kFloat, kMinusOne, kOne);
        break;
    }

    const auto blockBytes = static_cast<std::uint32_t>(24U + samples.size());
    const std::uint32_t transfer = format.srgb ? kTransferSrgb : kTransferLinear;
    const auto blockWidth = static_cast<std::uint32_t>(format.blockWidth - 1);
    const auto blockHeight = static_cast<std::uint32_t>(format.blockHeight - 1);

    std::vector<std::uint8_t> bytes;
    appendWord(bytes, 4U + blockBytes);
    appendWord(bytes, 0);
    appendWord(bytes, kVersion | (blockBytes << 16U));
    appendWord(bytes, colorModel | (kPrimariesBt709 << 8U) | (transfer << 16U));
    appendWord(bytes, blockWidth | (blockHeight << 8U));
    appendWord(bytes, 0);
    appendWord(bytes, 0);
    bytes.insert(bytes.end(), samples.begin(), samples.end());
    return bytes;
}

// A sample names its first bit, its length and its channel with the qualifiers of the channel, which the descriptor keeps less one, and the values of its lowest and highest values.
void KtxFileWriter::appendSample(std::vector<std::uint8_t>& bytes, std::uint32_t bitOffset, std::uint32_t bitLength, std::uint32_t channel, std::uint32_t lower, std::uint32_t upper) {
    appendWord(bytes, bitOffset | ((bitLength - 1U) << 16U) | (channel << 24U));
    appendWord(bytes, 0);
    appendWord(bytes, lower);
    appendWord(bytes, upper);
}

// The frame names its content size, which the reader checks before it makes a byte for the level.
std::vector<std::uint8_t> KtxFileWriter::compress(std::span<const std::uint8_t> plain) {
    std::vector<std::uint8_t> compressed(ZSTD_compressBound(plain.size()));
    const std::size_t size = ZSTD_compress(compressed.data(), compressed.size(), plain.data(), plain.size(), kZstandardLevel);
    if (ZSTD_isError(size) != 0) {
        throw std::runtime_error("A level of a KTX2 texture could not be compressed.");
    }

    compressed.resize(size);
    return compressed;
}

void KtxFileWriter::appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (std::uint32_t shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

void KtxFileWriter::appendLong(std::vector<std::uint8_t>& bytes, std::uint64_t value) {
    appendWord(bytes, static_cast<std::uint32_t>(value & 0xFFFFFFFFU));
    appendWord(bytes, static_cast<std::uint32_t>(value >> 32U));
}

void KtxFileWriter::putLong(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint64_t value) {
    for (std::size_t index = 0; index < 8; ++index) {
        bytes[offset + index] = static_cast<std::uint8_t>((value >> (8U * index)) & 0xFFU);
    }
}

} // namespace haylen::tools::model
