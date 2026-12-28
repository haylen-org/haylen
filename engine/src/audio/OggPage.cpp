#include "audio/OggPage.hpp"

#include <algorithm>
#include <numeric>

namespace haylen::audio {

consteval std::array<std::uint32_t, 256> OggPage::makeChecksumTable() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t index = 0; index < table.size(); ++index) {
        std::uint32_t value = index << 24U;
        for (int bit = 0; bit < 8; ++bit) {
            value = (value & 0x80000000U) != 0 ? (value << 1U) ^ 0x04C11DB7U : value << 1U;
        }

        table[index] = value;
    }

    return table;
}

const std::array<std::uint32_t, 256> OggPage::kChecksumTable = makeChecksumTable();

bool OggPage::holdsHeader(std::span<const std::uint8_t> bytes) noexcept {
    return bytes.size() >= kHeaderSize && bytes.size() >= kHeaderSize + bytes[kSegmentsOffset];
}

std::optional<OggPage> OggPage::parse(std::span<const std::uint8_t> bytes) noexcept {
    if (!std::ranges::equal(bytes.first(kCapture.size()), kCapture) || bytes[kCapture.size()] != 0) {
        return std::nullopt;
    }

    const std::span<const std::uint8_t> segments = getSegments(bytes);
    OggPage parsed;
    parsed.granule = readNumber(bytes.subspan(kGranuleOffset), 8);
    parsed.stream = static_cast<std::uint32_t>(readNumber(bytes.subspan(kStreamOffset), 4));
    parsed.headerSize = kHeaderSize + segments.size();
    parsed.size = std::accumulate(segments.begin(), segments.end(), parsed.headerSize);
    parsed.flags = bytes[kFlagsOffset];
    parsed.packetEnded = !segments.empty() && segments.back() < 255;
    return parsed;
}

std::span<const std::uint8_t> OggPage::getSegments(std::span<const std::uint8_t> bytes) noexcept {
    return bytes.subspan(kHeaderSize, bytes[kSegmentsOffset]);
}

bool OggPage::isIntact(std::span<const std::uint8_t> bytes) const noexcept {
    return bytes.size() >= size && checksum(bytes.first(size)) == readNumber(bytes.subspan(kChecksumOffset), 4);
}

std::uint64_t OggPage::readNumber(std::span<const std::uint8_t> bytes, std::size_t count) noexcept {
    std::uint64_t value = 0;
    for (std::size_t index = count; index-- > 0;) {
        value = (value << 8U) | bytes[index];
    }

    return value;
}

// The checksum of a page covers the whole page with the bytes of the checksum itself as zeros.
std::uint32_t OggPage::checksum(std::span<const std::uint8_t> page) noexcept {
    std::uint32_t value = 0;
    for (std::size_t index = 0; index < page.size(); ++index) {
        const std::uint8_t byte = index >= kChecksumOffset && index < kChecksumOffset + 4 ? 0 : page[index];
        value = (value << 8U) ^ kChecksumTable[((value >> 24U) ^ byte) & 0xFFU];
    }

    return value;
}

} // namespace haylen::audio
