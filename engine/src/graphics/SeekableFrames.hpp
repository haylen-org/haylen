#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace haylen::graphics {

// Data that Zstandard compresses in frames of their own, whose places a table after them lists in the seekable format of Zstandard, so a reader takes one part without decompressing what comes before it. The table lies in a frame that every reader of Zstandard skips, so the data decompresses as a whole everywhere.
class SeekableFrames final {
  public:
    // Where a frame lies in the compressed data and in the plain one.
    struct Frame {
        std::uint64_t offset = 0;
        std::uint64_t plainOffset = 0;
        std::uint64_t length = 0;
        std::uint64_t plainLength = 0;

        friend bool operator==(const Frame&, const Frame&) = default;
    };

    // The bytes at the end of the compressed data that tell how long the table is.
    static constexpr std::size_t kFooterBytes = 9;

    // Compresses the data in frames of so many plain bytes, the last one with the rest, or in one frame without a table when they all fit it. Throws `std::runtime_error` with the sentence of the caller when Zstandard fails.
    [[nodiscard]] static std::vector<std::uint8_t> compress(std::span<const std::uint8_t> plain, std::size_t frameBytes, int compression, std::string_view failure);

    // Decompresses every frame into exactly the bytes, and returns false for data that is damaged or holds another count of bytes.
    [[nodiscard]] static bool decompress(std::span<std::byte> plain, std::span<const std::uint8_t> compressed);

    // Whether the frames name exactly the size, and the table after them, if there is one, exactly the frames, which a reader checks before it makes room for the bytes.
    [[nodiscard]] static bool holds(std::span<const std::uint8_t> compressed, std::uint64_t plainLength);

    // The length of the table that the last bytes of the compressed data tell, or 0 for data without one.
    [[nodiscard]] static std::uint64_t getTableBytes(std::span<const std::uint8_t> footer) noexcept;

    // Reads the table, whose frames lie one after another from the start of the compressed data up to the table. Returns nothing for a table that does not cover the lengths.
    [[nodiscard]] static std::vector<Frame> readTable(std::span<const std::uint8_t> table, std::uint64_t length, std::uint64_t plainLength);

  private:
    // The numbers that start the frame of a table and that end it, the bits that every frame that readers skip shares with the first one, the length of what comes before the entries, and of an entry, which holds the two lengths of a frame, with a checksum of 4 bytes more where the footer says so.
    static constexpr std::uint32_t kSkippedFrame = 0x184D2A5E;
    static constexpr std::uint32_t kSkippedMask = 0xFFFFFFF0;
    static constexpr std::uint32_t kSeekable = 0x8F92EAB1;
    static constexpr std::size_t kHeaderBytes = 8;
    static constexpr std::size_t kEntryBytes = 8;
    static constexpr std::size_t kChecksumBytes = 4;
    static constexpr std::uint8_t kChecksumFlag = 0x80;

    [[nodiscard]] static std::uint32_t readWord(std::span<const std::uint8_t> bytes, std::size_t offset) noexcept;
    static void appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value);
};

} // namespace haylen::graphics
