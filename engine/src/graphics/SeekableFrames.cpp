#include "graphics/SeekableFrames.hpp"

#include <zstd.h>

#include <algorithm>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>

namespace haylen::graphics {

// Each frame names its content size, which a reader checks before it decompresses.
std::vector<std::uint8_t> SeekableFrames::compress(std::span<const std::uint8_t> plain, std::size_t frameBytes, int compression, std::string_view failure) {
    const std::size_t count = std::max<std::size_t>((plain.size() + frameBytes - 1) / frameBytes, 1);
    std::vector<std::uint8_t> compressed;
    std::vector<std::uint8_t> entries;
    std::vector<std::uint8_t> packed(ZSTD_compressBound(std::min(plain.size(), frameBytes)));
    for (std::size_t frame = 0; frame < count; ++frame) {
        const std::size_t offset = frame * frameBytes;
        const std::span<const std::uint8_t> part = plain.subspan(offset, std::min(frameBytes, plain.size() - offset));
        const std::size_t size = ZSTD_compress(packed.data(), packed.size(), part.data(), part.size(), compression);
        if (ZSTD_isError(size) != 0) {
            throw std::runtime_error(std::string(failure));
        }

        compressed.insert(compressed.end(), packed.begin(), packed.begin() + static_cast<std::ptrdiff_t>(size));
        appendWord(entries, static_cast<std::uint32_t>(size));
        appendWord(entries, static_cast<std::uint32_t>(part.size()));
    }

    if (count == 1) {
        return compressed;
    }

    appendWord(compressed, kSkippedFrame);
    appendWord(compressed, static_cast<std::uint32_t>(entries.size() + kFooterBytes));
    compressed.insert(compressed.end(), entries.begin(), entries.end());
    appendWord(compressed, static_cast<std::uint32_t>(count));
    compressed.push_back(0);
    appendWord(compressed, kSeekable);
    return compressed;
}

bool SeekableFrames::decompress(std::span<std::byte> plain, std::span<const std::uint8_t> compressed) {
    const std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> context(ZSTD_createDCtx(), &ZSTD_freeDCtx);
    if (context == nullptr) {
        throw std::bad_alloc();
    }

    const std::size_t written = ZSTD_decompressDCtx(context.get(), plain.data(), plain.size(), compressed.data(), compressed.size());
    return ZSTD_isError(written) == 0 && written == plain.size();
}

// A frame that readers skip names no content. An unknown size counts as damage, as an error does, since both lie past every length that a caller asks for. A table that names other frames than the ones before it is damage too, which a reader of a part would only meet later.
bool SeekableFrames::holds(std::span<const std::uint8_t> compressed, std::uint64_t plainLength) {
    std::vector<Frame> frames;
    std::uint64_t offset = 0;
    std::uint64_t found = 0;
    while (offset < compressed.size()) {
        const std::span<const std::uint8_t> rest = compressed.subspan(static_cast<std::size_t>(offset));
        const std::uint64_t content = ZSTD_getFrameContentSize(rest.data(), rest.size());
        const std::size_t length = ZSTD_findFrameCompressedSize(rest.data(), rest.size());
        if (ZSTD_isError(length) != 0 || length == 0 || content > plainLength - found) {
            return false;
        }

        const std::span<const std::uint8_t> frame = rest.first(length);
        if (length >= kHeaderBytes + kFooterBytes && (readWord(frame, 0) & kSkippedMask) == (kSkippedFrame & kSkippedMask) && getTableBytes(frame.last(kFooterBytes)) != 0) {
            return length == rest.size() && readTable(frame, compressed.size(), plainLength) == frames;
        }

        frames.push_back({.offset = offset, .plainOffset = found, .length = length, .plainLength = content});
        offset += length;
        found += content;
    }

    return found == plainLength;
}

std::uint64_t SeekableFrames::getTableBytes(std::span<const std::uint8_t> footer) noexcept {
    if (footer.size() != kFooterBytes || readWord(footer, 5) != kSeekable) {
        return 0;
    }

    const std::size_t entry = kEntryBytes + ((footer[4] & kChecksumFlag) != 0 ? kChecksumBytes : 0);
    return kHeaderBytes + std::uint64_t{readWord(footer, 0)} * entry + kFooterBytes;
}

std::vector<SeekableFrames::Frame> SeekableFrames::readTable(std::span<const std::uint8_t> table, std::uint64_t length, std::uint64_t plainLength) {
    if (table.size() < kHeaderBytes + kFooterBytes || getTableBytes(table.last(kFooterBytes)) != table.size() || table.size() > length || readWord(table, 0) != kSkippedFrame) {
        return {};
    }

    const std::size_t count = readWord(table, table.size() - kFooterBytes);
    const std::size_t entry = count > 0 ? (table.size() - kHeaderBytes - kFooterBytes) / count : kEntryBytes;
    std::vector<Frame> frames;
    frames.reserve(count);
    std::uint64_t offset = 0;
    std::uint64_t plainOffset = 0;
    for (std::size_t frame = 0; frame < count; ++frame) {
        const std::size_t place = kHeaderBytes + frame * entry;
        frames.push_back({.offset = offset, .plainOffset = plainOffset, .length = readWord(table, place), .plainLength = readWord(table, place + 4)});
        offset += frames.back().length;
        plainOffset += frames.back().plainLength;
    }

    return offset == length - table.size() && plainOffset == plainLength ? frames : std::vector<Frame>{};
}

std::uint32_t SeekableFrames::readWord(std::span<const std::uint8_t> bytes, std::size_t offset) noexcept {
    std::uint32_t value = 0;
    for (std::size_t index = 0; index < 4; ++index) {
        value |= static_cast<std::uint32_t>(bytes[offset + index]) << (8U * index);
    }

    return value;
}

void SeekableFrames::appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (std::uint32_t shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

} // namespace haylen::graphics
