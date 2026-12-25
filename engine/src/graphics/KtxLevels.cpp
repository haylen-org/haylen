#include "graphics/KtxLevels.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <span>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "graphics/BasisTexture.hpp"
#include "graphics/KtxTexture.hpp"
#include "graphics/KtxWriter.hpp"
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

    format = KtxTexture::findFormat(vulkanFormat);
    if (format) {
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

bool KtxLevels::openRows() {
    const bool plain = scheme == KtxTexture::kNoSupercompression;
    if (!format || images != 1 || KtxTexture::readWord(header, kLayersField) > 0 || depth > 0 || (!plain && scheme != KtxTexture::kZstandard)) {
        return false;
    }

    const gpu::Device::ImageDesc shape{.width = width, .height = height, .layers = 1, .format = *format};
    for (int index = 0; index < getCount(); ++index) {
        Level& level = levels[static_cast<std::size_t>(index)];
        const bool inside = level.offset <= size && level.length <= size - level.offset;
        if (!inside || level.plainLength != gpu::ImageInfo::getLevelBytes(shape, index) || (plain && level.length != level.plainLength)) {
            throw describeDamage();
        }

        if (plain) {
            continue;
        }

        readFrames(level);
        const std::uint64_t most = getRowBytes(index) * KtxWriter::kFrameRows;
        if (std::ranges::any_of(level.frames, [most](const SeekableFrames::Frame& frame) { return frame.plainLength > most; })) {
            return false;
        }
    }

    return true;
}

void KtxLevels::readFrames(Level& level) const {
    std::uint64_t tableBytes = 0;
    if (level.length > SeekableFrames::kFooterBytes) {
        tableBytes = SeekableFrames::getTableBytes(readRange(level.offset + level.length - SeekableFrames::kFooterBytes, SeekableFrames::kFooterBytes));
    }

    if (tableBytes == 0) {
        level.frames = {{.length = level.length, .plainLength = level.plainLength}};
        return;
    }

    if (tableBytes > level.length) {
        throw describeDamage();
    }

    level.frames = SeekableFrames::readTable(readRange(level.offset + level.length - tableBytes, tableBytes), level.length, level.plainLength);
    if (level.frames.empty()) {
        throw describeDamage();
    }
}

std::uint64_t KtxLevels::getRowBytes(int level) const noexcept {
    return gpu::ImageInfo::getRowBytes(*format, std::max(width >> level, 1));
}

// The frames that hold a byte of the range, which lie one after another.
std::span<const SeekableFrames::Frame> KtxLevels::findFrames(int level, std::uint64_t first, std::uint64_t bytes) const noexcept {
    const std::vector<SeekableFrames::Frame>& frames = levels[static_cast<std::size_t>(level)].frames;
    const auto from = std::ranges::partition_point(frames, [first](const SeekableFrames::Frame& frame) { return frame.plainOffset + frame.plainLength <= first; });
    const auto to = std::ranges::partition_point(frames, [first, bytes](const SeekableFrames::Frame& frame) { return frame.plainOffset < first + bytes; });
    return {from, to};
}

std::vector<std::uint8_t> KtxLevels::readRows(int level, int first, int count) const {
    const Level& stored = levels[static_cast<std::size_t>(level)];
    const std::uint64_t offset = getRowBytes(level) * static_cast<std::uint64_t>(first);
    const std::uint64_t bytes = getRowBytes(level) * static_cast<std::uint64_t>(count);
    if (scheme == KtxTexture::kNoSupercompression) {
        return readRange(stored.offset + offset, bytes);
    }

    const std::span<const SeekableFrames::Frame> frames = findFrames(level, offset, bytes);
    return readRange(stored.offset + frames.front().offset, frames.back().offset + frames.back().length - frames.front().offset);
}

std::vector<std::byte> KtxLevels::decodeRows(int level, int first, int count, std::span<const std::uint8_t> stored) const {
    const std::uint64_t offset = getRowBytes(level) * static_cast<std::uint64_t>(first);
    const std::uint64_t bytes = getRowBytes(level) * static_cast<std::uint64_t>(count);
    if (scheme == KtxTexture::kNoSupercompression) {
        const std::span<const std::byte> plain = std::as_bytes(stored);
        return {plain.begin(), plain.end()};
    }

    const std::span<const SeekableFrames::Frame> frames = findFrames(level, offset, bytes);
    const std::uint64_t plainStart = frames.front().plainOffset;
    std::vector<std::byte> rows(static_cast<std::size_t>(frames.back().plainOffset + frames.back().plainLength - plainStart));
    if (!SeekableFrames::holds(stored, rows.size()) || !SeekableFrames::decompress(rows, stored)) {
        throw describeDamage();
    }

    rows.erase(rows.begin(), rows.begin() + static_cast<std::ptrdiff_t>(offset - plainStart));
    rows.resize(static_cast<std::size_t>(bytes));
    return rows;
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
    reader->readOrWait(start + offset, bytes);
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
