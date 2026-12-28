#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "audio/OggPage.hpp"

namespace haylen::io {
class PackageReader;
}

namespace haylen::audio {

// The pages of an Ogg file after which decoding can start, each with its offset and the frames that the file holds up to its end. Decoding in order records the pages it reads, and a search for a frame that the known pages do not bound closely bisects the file through range reads and then hops the page headers of a short span, so a seek reads a few pages of a file of any length. Only one thread at a time uses an index.
class OggPageIndex final {
  public:
    // A page whose last packet ends on it, with the granule position of that packet, the frames decoded up to its end, so the next page starts a packet.
    struct Page {
        std::uint64_t offset = 0;
        std::uint64_t frames = 0;
    };

    // Tells whether a file starts with an Ogg page whose first packet starts with the bytes.
    [[nodiscard]] static bool startsWith(io::PackageReader& reader, std::span<const std::uint8_t> bytes);

    explicit OggPageIndex(io::PackageReader& value);

    // Records pages again from an offset where a page starts, as decoding moves there.
    void restart(std::uint64_t offset) noexcept;

    // Records the pages whose headers the bytes of the file at the offset hold whole, on from the page where recording stands, and stops recording at bytes that are not a page.
    void record(std::uint64_t offset, std::span<const std::uint8_t> bytes);

    // Returns the last page that ends at or before the frame, or none when the frame comes before every such page.
    [[nodiscard]] std::optional<Page> find(std::uint64_t frame);

    // Returns the last whole page of the file that a packet ends on, whose granule position counts the frames up to the end of the file, or none when the end of the file holds no such page.
    [[nodiscard]] std::optional<OggPage> readLast();

  private:
    // The decoder of Vorbis counts frames in 31 bits, so pages past that count never start decoding.
    static constexpr std::uint64_t kLargestFrames = 0x7FFFFFFF;

    // A span of the file no wider than this is searched by hopping its page headers instead of bisecting it, and a bisection reads this much at a time to find a page.
    static constexpr std::uint64_t kHopSpan = std::uint64_t{16} * 1024;
    static constexpr std::size_t kProbeSize = std::size_t{8} * 1024;

    // Tells whether decoding can start after the page: its last packet ends on it with a granule position that the decoder counts.
    [[nodiscard]] static bool isResumable(const OggPage& page) noexcept;

    [[nodiscard]] std::optional<OggPage> readHeader(std::uint64_t offset);
    [[nodiscard]] std::optional<OggPage> readCheckedPage(std::uint64_t offset);
    [[nodiscard]] std::optional<Page> synchronize(std::uint64_t from, std::uint64_t to);
    void add(const Page& page);

    io::PackageReader& reader;
    std::vector<Page> pages;
    std::optional<std::uint64_t> recording;
    std::array<std::uint8_t, OggPage::kLargestHeader> headerBytes{};
    std::vector<std::uint8_t> probeBytes;
    std::vector<std::uint8_t> pageBytes;
};

} // namespace haylen::audio
