#include "graphics/KtxLevels.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <span>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "graphics/BasisTexture.hpp"
#include "graphics/KtxTexture.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::graphics {

std::optional<KtxLevels> KtxLevels::open(std::shared_ptr<io::PackageReader> source, std::uint64_t offset, std::uint64_t length, int maxSide, std::string_view file) {
    if (length < KtxTexture::kHeaderBytes) {
        return std::nullopt;
    }

    KtxLevels opened;
    opened.reader = std::move(source);
    opened.start = offset;
    opened.size = length;
    opened.name = file;
    opened.header = opened.readRange(0, KtxTexture::kHeaderBytes);
    if (!KtxTexture::isKtx(opened.header)) {
        return std::nullopt;
    }

    const std::uint32_t pixelWidth = KtxTexture::readWord(opened.header, kWidthField);
    const std::uint32_t pixelHeight = KtxTexture::readWord(opened.header, kHeightField);
    const std::uint32_t pixelDepth = KtxTexture::readWord(opened.header, kDepthField);
    KtxTexture::checkSize(pixelWidth, pixelHeight, pixelDepth, maxSide, file);
    opened.width = static_cast<int>(pixelWidth);
    opened.height = static_cast<int>(pixelHeight);
    opened.depth = static_cast<int>(pixelDepth);
    opened.images = std::uint64_t{std::max(KtxTexture::readWord(opened.header, kLayersField), 1U)} * std::max(KtxTexture::readWord(opened.header, kFacesField), 1U);
    opened.scheme = KtxTexture::readWord(opened.header, kSchemeField);

    const std::uint32_t count = std::max(KtxTexture::readWord(opened.header, kLevelsField), 1U);
    const std::uint32_t most = static_cast<std::uint32_t>(std::bit_width(std::max({pixelWidth, pixelHeight, pixelDepth})));
    if (count > most) {
        throw opened.describeDamage();
    }

    const std::vector<std::uint8_t> index = opened.readRange(KtxTexture::kHeaderBytes, std::uint64_t{count} * KtxTexture::kLevelIndexBytes);
    opened.levels.reserve(count);
    for (std::size_t entry = 0; entry < index.size(); entry += KtxTexture::kLevelIndexBytes) {
        opened.levels.push_back({.offset = KtxTexture::readLong(index, entry), .length = KtxTexture::readLong(index, entry + 8), .plainLength = KtxTexture::readLong(index, entry + 16)});
    }

    const std::uint32_t descriptorLength = KtxTexture::readWord(opened.header, kDescriptorField + 4);
    if (descriptorLength > kMaxDescriptorBytes) {
        throw opened.describeDamage();
    }

    opened.descriptor = opened.readRange(KtxTexture::readWord(opened.header, kDescriptorField), descriptorLength);
    opened.globalOffset = KtxTexture::readLong(opened.header, kGlobalField);
    opened.globalLength = KtxTexture::readLong(opened.header, kGlobalField + 8);
    opened.readBlock();
    return opened;
}

// Basis Universal transcodes to blocks of 4 by 4 pixels, besides its HDR in blocks of 6 by 6, which transcodes to either.
void KtxLevels::readBlock() {
    const std::uint32_t vulkanFormat = KtxTexture::readWord(header, kFormatField);
    if (vulkanFormat == BasisTexture::kVulkanFormat) {
        blockWidth = getModel() == kUastcHdr6x6Model ? 12 : 4;
        blockHeight = blockWidth;
        return;
    }

    if (const std::optional<gpu::Device::PixelFormat> format = KtxTexture::findFormat(vulkanFormat)) {
        const gpu::ImageInfo::Block block = gpu::ImageInfo::getBlock(*format);
        blockWidth = block.width;
        blockHeight = block.height;
    }
}

// A texture whose own size cuts a block loads only on a device that takes such sizes, so every level of it may start one there.
bool KtxLevels::canStart(int level) const noexcept {
    const auto fits = [this](int first) { return (width >> first) % blockWidth == 0 && (height >> first) % blockHeight == 0; };
    return level == 0 || !fits(0) || (fits(level) && (width >> level) > 0 && (height >> level) > 0);
}

std::vector<std::uint8_t> KtxLevels::read(int first) const {
    const auto kept = std::span(levels).subspan(static_cast<std::size_t>(first));
    std::vector<std::uint8_t> file = header;
    writeWord(file, kWidthField, static_cast<std::uint32_t>(std::max(width >> first, 1)));
    writeWord(file, kHeightField, static_cast<std::uint32_t>(std::max(height >> first, 1)));
    writeWord(file, kDepthField, depth > 0 ? static_cast<std::uint32_t>(std::max(depth >> first, 1)) : 0U);
    writeWord(file, kLevelsField, static_cast<std::uint32_t>(kept.size()));
    writeLong(file, kValuesField, 0);
    file.resize(KtxTexture::kHeaderBytes + kept.size() * KtxTexture::kLevelIndexBytes);

    writeWord(file, kDescriptorField, static_cast<std::uint32_t>(file.size()));
    file.insert(file.end(), descriptor.begin(), descriptor.end());

    const std::vector<std::uint8_t> global = readGlobal(first);
    writeLong(file, kGlobalField, global.empty() ? 0 : append(file, global));
    writeLong(file, kGlobalField + 8, global.size());

    for (std::size_t place = 0; place < kept.size(); ++place) {
        const Level& level = kept[place];
        const std::size_t offset = append(file, readRange(level.offset, level.length));
        const std::size_t entry = KtxTexture::kHeaderBytes + place * KtxTexture::kLevelIndexBytes;
        writeLong(file, entry, offset);
        writeLong(file, entry + 8, level.length);
        writeLong(file, entry + 16, level.plainLength);
    }

    return file;
}

std::vector<std::uint8_t> KtxLevels::readGlobal(int first) const {
    const Records records = getRecords();
    std::vector<std::uint8_t> global = readRange(globalOffset, globalLength);
    if (records.bytes == 0 || first == 0) {
        return global;
    }

    // The images are counted against the bytes first, so the product stays within its numbers.
    if (images > global.size() / records.bytes) {
        throw describeDamage();
    }

    const std::uint64_t skipped = images * static_cast<std::uint64_t>(first) * records.bytes;
    if (skipped > global.size() || records.header > global.size() - skipped) {
        throw describeDamage();
    }

    const auto from = global.begin() + static_cast<std::ptrdiff_t>(records.header);
    global.erase(from, from + static_cast<std::ptrdiff_t>(skipped));
    return global;
}

// The files that Basis Universal wrote before its scheme for HDR in blocks of 6 by 6 had a number name them by the scheme of ETC1S and hold shorter records.
KtxLevels::Records KtxLevels::getRecords() const noexcept {
    if (scheme == kBasisLzScheme) {
        return getModel() == kEtc1sModel ? Records{.header = 20, .bytes = 20} : Records{.header = 0, .bytes = 8};
    }

    return scheme == kUastcHdr6x6Scheme ? Records{.header = 0, .bytes = 12} : Records{};
}

std::uint8_t KtxLevels::getModel() const noexcept {
    return descriptor.size() > kModelField ? descriptor[kModelField] : std::uint8_t{0};
}

bool KtxLevels::isWaiting(std::uint64_t offset) const noexcept {
    return reader->isWaiting(offset);
}

// The size of the file bounds every range before a byte is made for it.
std::vector<std::uint8_t> KtxLevels::readRange(std::uint64_t offset, std::uint64_t length) const {
    if (offset > size || length > size - offset) {
        throw describeDamage();
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
    reader->readExactly(start + offset, bytes);
    return bytes;
}

std::runtime_error KtxLevels::describeDamage() const {
    return std::runtime_error(KtxTexture::describe(name) + " is damaged, or it is not a KTX2 file.");
}

// Adds a part after the bytes, on the next multiple of the alignment, and returns where it starts.
std::size_t KtxLevels::append(std::vector<std::uint8_t>& bytes, const std::vector<std::uint8_t>& part) {
    bytes.resize((bytes.size() + kAlignment - 1) / kAlignment * kAlignment);
    const std::size_t offset = bytes.size();
    bytes.insert(bytes.end(), part.begin(), part.end());
    return offset;
}

void KtxLevels::writeWord(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint32_t value) noexcept {
    for (std::size_t index = 0; index < 4; ++index) {
        bytes[offset + index] = static_cast<std::uint8_t>(value >> (8U * index));
    }
}

void KtxLevels::writeLong(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint64_t value) noexcept {
    writeWord(bytes, offset, static_cast<std::uint32_t>(value));
    writeWord(bytes, offset + 4, static_cast<std::uint32_t>(value >> 32U));
}

} // namespace haylen::graphics
