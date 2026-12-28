#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace haylen::audio {

// The header of one page of an Ogg file, which tells the size of the page, the stream it belongs to and how its bytes divide into the segments of packets. A packet goes on over segments of 255 bytes and ends on the first shorter one, on this page or on a later page of its stream.
class OggPage final {
  public:
    static constexpr std::size_t kLargestHeader = 27 + 255;
    static constexpr std::size_t kLargestPage = kLargestHeader + std::size_t{255} * 255;

    // The bytes that every page starts with.
    static constexpr std::array<std::uint8_t, 4> kCapture{'O', 'g', 'g', 'S'};

    // The granule position of a page that no packet ends on.
    static constexpr std::uint64_t kNoGranule = ~std::uint64_t{0};

    // Tells whether the bytes from the start of a page hold its whole header, which `parse` needs.
    [[nodiscard]] static bool holdsHeader(std::span<const std::uint8_t> bytes) noexcept;

    // Parses the header at the start of the bytes, which hold it whole, or returns none when they are not a page.
    [[nodiscard]] static std::optional<OggPage> parse(std::span<const std::uint8_t> bytes) noexcept;

    // Tells whether the bytes from the start of the page hold the page whole and match its checksum, which tells a page from bytes that only look like one and from a damaged page.
    [[nodiscard]] bool isIntact(std::span<const std::uint8_t> bytes) const noexcept;

    [[nodiscard]] std::uint64_t getGranule() const noexcept {
        return granule;
    }
    [[nodiscard]] std::uint32_t getStream() const noexcept {
        return stream;
    }
    [[nodiscard]] std::size_t getHeaderSize() const noexcept {
        return headerSize;
    }

    [[nodiscard]] std::size_t getSegmentCount() const noexcept {
        return headerSize - kHeaderSize;
    }

    // The size of the page with its header.
    [[nodiscard]] std::size_t getSize() const noexcept {
        return size;
    }

    // Whether the page starts with the rest of a packet that started on an earlier page.
    [[nodiscard]] bool isContinued() const noexcept {
        return (flags & kContinued) != 0;
    }

    // Whether the page ends its stream.
    [[nodiscard]] bool isLast() const noexcept {
        return (flags & kLast) != 0;
    }

    // Whether the last packet of the page ends on it, so the next page starts a packet.
    [[nodiscard]] bool endsPacket() const noexcept {
        return packetEnded;
    }

    // The sizes of the segments of a page whose header the bytes hold.
    [[nodiscard]] static std::span<const std::uint8_t> getSegments(std::span<const std::uint8_t> bytes) noexcept;

  private:
    static constexpr std::size_t kHeaderSize = 27;
    static constexpr std::size_t kFlagsOffset = 5;
    static constexpr std::size_t kGranuleOffset = 6;
    static constexpr std::size_t kStreamOffset = 14;
    static constexpr std::size_t kChecksumOffset = 22;
    static constexpr std::size_t kSegmentsOffset = 26;
    static constexpr std::uint8_t kContinued = 1;
    static constexpr std::uint8_t kLast = 4;
    static const std::array<std::uint32_t, 256> kChecksumTable;

    static consteval std::array<std::uint32_t, 256> makeChecksumTable();
    [[nodiscard]] static std::uint64_t readNumber(std::span<const std::uint8_t> bytes, std::size_t count) noexcept;
    [[nodiscard]] static std::uint32_t checksum(std::span<const std::uint8_t> page) noexcept;

    std::uint64_t granule = 0;
    std::uint32_t stream = 0;
    std::size_t headerSize = 0;
    std::size_t size = 0;
    std::uint8_t flags = 0;
    bool packetEnded = false;
};

} // namespace haylen::audio
