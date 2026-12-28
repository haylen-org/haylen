#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace haylen::test {

// Edits the pages of Ogg files in memory, so a test changes the bytes of a page and keeps its checksum valid, as the program that wrote it would.
class OggPages final {
  public:
    // The size of the page at an offset, or 0 when the file holds no whole page there.
    [[nodiscard]] static std::size_t getSize(std::span<const std::uint8_t> file, std::size_t offset) noexcept;

    // The offsets of the pages that follow one another from the start of the file.
    [[nodiscard]] static std::vector<std::size_t> find(std::span<const std::uint8_t> file);

    // Writes the checksum of the page at the offset, which covers the whole page with the bytes of the checksum as zeros.
    static void sign(std::span<std::uint8_t> file, std::size_t offset) noexcept;

    // Returns the pages of one packet of the headers of a file, in the stream of the page that the bytes start with.
    [[nodiscard]] static std::vector<std::uint8_t> makeHeader(std::span<const std::uint8_t> stream, std::span<const std::uint8_t> packet);

  private:
    static constexpr std::size_t kHeaderSize = 27;
};

} // namespace haylen::test
