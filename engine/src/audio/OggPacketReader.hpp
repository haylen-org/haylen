#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "audio/OggPage.hpp"
#include "audio/OggPageIndex.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::audio {

// Reads the packets of the first stream of an Ogg file in order, through a window that holds one page whole and the pages after it, and records the pages that it reads in an index, so a seek starts at a page near its place. Every page passes its checksum before its packets come out, and a damaged one throws `std::runtime_error`. The stream ends with its last page, with a page of another stream or where the file ends, whose cut page gives no packets. Only one thread at a time uses a reader.
class OggPacketReader final {
  public:
    // The bytes of the window, which hold the largest page and what one check of `io::PackageReader::isWaiting` asks about.
    static constexpr std::size_t kWindowSize = io::PackageReader::kReadyBytes;

    // The decoder of the packets counts its frames up to the largest number.
    OggPacketReader(std::shared_ptr<io::PackageReader> value, std::uint64_t largestFrames);

    // Goes on from an offset where a page starts.
    void restart(std::uint64_t offset) noexcept;

    // Goes on after the page at the offset, and tells whether the stream has that page.
    [[nodiscard]] bool restartAfter(std::uint64_t offset);

    // Reads the next packet, and tells whether the stream had one. Throws `std::runtime_error` for a packet larger than the most that a sound reads at once.
    [[nodiscard]] bool read();

    // Passes over the next packet of any size, such as the tags of a file with its cover, and tells whether the stream had one.
    [[nodiscard]] bool skip();

    // The packet read last, which stays until the next one is read.
    [[nodiscard]] std::span<const std::uint8_t> getPacket() const noexcept {
        return packet;
    }

    // The page that the packet read last ends on, the offset of the page after it, and whether no other packet ends on that page.
    [[nodiscard]] const OggPage& getPage() const noexcept {
        return *page;
    }
    [[nodiscard]] std::uint64_t getNextPage() const noexcept {
        return pageOffset + page->getSize();
    }
    [[nodiscard]] bool isPageDone() const noexcept;

    // The number of the stream that the packets come from, which the first page names.
    [[nodiscard]] std::uint32_t getStream() const noexcept {
        return stream.value_or(0);
    }

    [[nodiscard]] OggPageIndex& getIndex() noexcept {
        return index;
    }

    // Tells whether the bytes that the next read of the file takes have not arrived.
    [[nodiscard]] bool isWaiting() const noexcept {
        return file->isWaiting(windowOffset + windowSize);
    }

  private:
    static constexpr std::size_t kLargestPacket = std::size_t{1024} * 1024;

    [[nodiscard]] bool advance(bool keep);
    [[nodiscard]] std::span<const std::uint8_t> takeSegments(bool& open) noexcept;
    [[nodiscard]] bool readPage();
    [[nodiscard]] std::span<const std::uint8_t> load(std::uint64_t offset, std::size_t size);
    [[nodiscard]] std::span<const std::uint8_t> getWindow(std::uint64_t offset) const noexcept;
    [[nodiscard]] std::span<const std::uint8_t> getSegments() const noexcept {
        return OggPage::getSegments(getWindow(pageOffset));
    }

    std::shared_ptr<io::PackageReader> file;
    OggPageIndex index;
    std::vector<std::uint8_t> window;
    std::uint64_t windowOffset = 0;
    std::size_t windowSize = 0;

    // The page that the packets come from, or none while the page at the offset is not read yet, with the segments and the bytes of its body that they took. The window holds the page until the next one is read.
    std::optional<OggPage> page;
    std::uint64_t pageOffset = 0;
    std::size_t segmentsTaken = 0;
    std::size_t bytesTaken = 0;
    std::optional<std::uint32_t> stream;
    std::vector<std::uint8_t> packet;
};

} // namespace haylen::audio
