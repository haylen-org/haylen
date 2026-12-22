#include "content/KtxFileWriter.hpp"

#include <zstd.h>

#include <algorithm>
#include <format>
#include <memory>
#include <stdexcept>

#include "graphics/KtxTexture.hpp"

namespace haylen::tools::content {

// The file holds the identifier and the header, the level index with the largest level first, the data format descriptor and the levels with the smallest first, as KTX2 lays them out, without the alignment that a supercompressed file leaves out.
std::vector<std::uint8_t> KtxFileWriter::writeHalfFloats(int width, int height, std::span<const std::vector<std::uint16_t>> levels) {
    if (width < 1 || height < 1 || levels.empty()) {
        throw std::invalid_argument("A KTX2 texture needs a size of at least one pixel and at least one level.");
    }

    std::vector<std::vector<std::uint8_t>> compressed;
    compressed.reserve(levels.size());
    for (std::size_t level = 0; level < levels.size(); ++level) {
        const std::size_t columns = static_cast<std::size_t>(std::max(1, width >> level));
        const std::size_t rows = static_cast<std::size_t>(std::max(1, height >> level));
        if (levels[level].size() != columns * rows * 4U) {
            throw std::invalid_argument(std::format("The level {} of a KTX2 texture of {} by {} pixels needs the four half floats of {} by {} pixels.", level, width, height, columns, rows));
        }

        compressed.push_back(compress(levels[level]));
    }

    const std::vector<std::uint8_t> descriptor = describeFormat();
    const auto levelCount = static_cast<std::uint32_t>(levels.size());
    const std::size_t descriptorOffset = graphics::KtxTexture::kHeaderBytes + levels.size() * graphics::KtxTexture::kLevelIndexBytes;

    std::vector<std::uint8_t> bytes(graphics::KtxTexture::kIdentifier.begin(), graphics::KtxTexture::kIdentifier.end());
    appendWord(bytes, kRgba16Float);
    appendWord(bytes, kChannelBytes);
    appendWord(bytes, static_cast<std::uint32_t>(width));
    appendWord(bytes, static_cast<std::uint32_t>(height));
    appendWord(bytes, 0);
    appendWord(bytes, 0);
    appendWord(bytes, 1);
    appendWord(bytes, levelCount);
    appendWord(bytes, graphics::KtxTexture::kZstandard);
    appendWord(bytes, static_cast<std::uint32_t>(descriptorOffset));
    appendWord(bytes, static_cast<std::uint32_t>(descriptor.size()));
    appendWord(bytes, 0);
    appendWord(bytes, 0);
    appendLong(bytes, 0);
    appendLong(bytes, 0);

    bytes.resize(descriptorOffset);
    bytes.insert(bytes.end(), descriptor.begin(), descriptor.end());

    // Each entry of the level index names where its level lies, its compressed length and the length of its half floats.
    for (std::size_t level = levels.size(); level-- > 0;) {
        const std::size_t entry = graphics::KtxTexture::kHeaderBytes + level * graphics::KtxTexture::kLevelIndexBytes;
        putLong(bytes, entry, bytes.size());
        putLong(bytes, entry + 8, compressed[level].size());
        putLong(bytes, entry + 16, levels[level].size() * kChannelBytes);
        bytes.insert(bytes.end(), compressed[level].begin(), compressed[level].end());
    }

    return bytes;
}

// The basic block describes linear RGBA with the primaries of BT.709, the primaries of sRGB, and four signed float samples of 16 bits, whose planes a supercompressed file leaves unsized.
std::vector<std::uint8_t> KtxFileWriter::describeFormat() {
    static constexpr std::uint32_t kBlockBytes = kDescriptorBytes - 4;
    static constexpr std::uint32_t kVersion = 2;
    static constexpr std::uint32_t kColorModelRgbsda = 1;
    static constexpr std::uint32_t kPrimariesBt709 = 1;
    static constexpr std::uint32_t kTransferLinear = 1;
    static constexpr std::uint32_t kSignedFloat = 0xC0;
    static constexpr std::uint32_t kAlpha = 15;
    static constexpr std::uint32_t kMinusOne = 0xBF800000;
    static constexpr std::uint32_t kOne = 0x3F800000;

    std::vector<std::uint8_t> bytes;
    appendWord(bytes, static_cast<std::uint32_t>(kDescriptorBytes));
    appendWord(bytes, 0);
    appendWord(bytes, kVersion | (kBlockBytes << 16U));
    appendWord(bytes, kColorModelRgbsda | (kPrimariesBt709 << 8U) | (kTransferLinear << 16U));
    appendWord(bytes, 0);
    appendWord(bytes, 0);
    appendWord(bytes, 0);
    for (std::uint32_t channel = 0; channel < 4; ++channel) {
        const std::uint32_t id = channel == 3 ? kAlpha : channel;
        appendWord(bytes, (channel * 16U) | (15U << 16U) | ((id | kSignedFloat) << 24U));
        appendWord(bytes, 0);
        appendWord(bytes, kMinusOne);
        appendWord(bytes, kOne);
    }

    return bytes;
}

// The half floats go into the file in little-endian order on every machine, and the frame names its content size, which the reader checks before it makes a byte for the level.
std::vector<std::uint8_t> KtxFileWriter::compress(std::span<const std::uint16_t> halves) {
    std::vector<std::uint8_t> plain;
    plain.reserve(halves.size() * kChannelBytes);
    for (const std::uint16_t half : halves) {
        plain.push_back(static_cast<std::uint8_t>(half & 0xFFU));
        plain.push_back(static_cast<std::uint8_t>(half >> 8U));
    }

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

} // namespace haylen::tools::content
