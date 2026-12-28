#include "support/OggPages.hpp"

#include <algorithm>
#include <array>
#include <numeric>

namespace haylen::test {

std::size_t OggPages::getSize(std::span<const std::uint8_t> file, std::size_t offset) noexcept {
    static constexpr std::array<std::uint8_t, 4> kCapture{'O', 'g', 'g', 'S'};
    if (offset > file.size() || file.size() - offset < kHeaderSize || !std::ranges::equal(file.subspan(offset, kCapture.size()), kCapture)) {
        return 0;
    }

    const std::span<const std::uint8_t> page = file.subspan(offset);
    const std::size_t count = page[kHeaderSize - 1];
    if (page.size() < kHeaderSize + count) {
        return 0;
    }

    const std::span<const std::uint8_t> segments = page.subspan(kHeaderSize, count);
    const std::size_t size = std::accumulate(segments.begin(), segments.end(), kHeaderSize + count);
    return size <= page.size() ? size : 0;
}

std::vector<std::size_t> OggPages::find(std::span<const std::uint8_t> file) {
    std::vector<std::size_t> offsets;
    std::size_t offset = 0;
    for (std::size_t size = getSize(file, offset); size > 0; size = getSize(file, offset)) {
        offsets.push_back(offset);
        offset += size;
    }

    return offsets;
}

void OggPages::sign(std::span<std::uint8_t> file, std::size_t offset) noexcept {
    const std::span<std::uint8_t> page = file.subspan(offset, getSize(file, offset));
    std::ranges::fill(page.subspan(22, 4), std::uint8_t{0});
    std::uint32_t checksum = 0;
    for (const std::uint8_t byte : page) {
        checksum ^= static_cast<std::uint32_t>(byte) << 24U;
        for (int bit = 0; bit < 8; ++bit) {
            checksum = (checksum & 0x80000000U) != 0 ? (checksum << 1U) ^ 0x04C11DB7U : checksum << 1U;
        }
    }

    for (std::size_t byte = 0; byte < 4; ++byte) {
        page[22 + byte] = static_cast<std::uint8_t>(checksum >> (8 * byte));
    }
}

// A page holds at most 255 segments of 255 bytes, and a packet ends on a shorter segment, which may hold no byte.
std::vector<std::uint8_t> OggPages::makeHeader(std::span<const std::uint8_t> stream, std::span<const std::uint8_t> packet) {
    std::vector<std::uint8_t> made;
    std::size_t segmentsLeft = packet.size() / 255 + 1;
    bool continued = false;
    while (segmentsLeft > 0) {
        const std::size_t offset = made.size();
        const std::size_t count = std::min<std::size_t>(segmentsLeft, 255);
        segmentsLeft -= count;

        made.insert(made.end(), stream.begin(), stream.begin() + static_cast<std::ptrdiff_t>(kHeaderSize));
        made[offset + 5] = continued ? 1 : 0;
        std::fill_n(made.begin() + static_cast<std::ptrdiff_t>(offset + 6), 8, std::uint8_t{0});
        made[offset + 26] = static_cast<std::uint8_t>(count);
        made.insert(made.end(), count, std::uint8_t{255});
        if (segmentsLeft == 0) {
            made.back() = static_cast<std::uint8_t>(packet.size() % 255);
        }

        const std::span<const std::uint8_t> bytes = packet.first(std::min(packet.size(), count * 255));
        made.insert(made.end(), bytes.begin(), bytes.end());
        packet = packet.subspan(bytes.size());
        sign(made, offset);
        continued = true;
    }

    return made;
}

} // namespace haylen::test
