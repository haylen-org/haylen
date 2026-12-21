#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::net {

// The field sections of HTTP/3 in QPACK, with the static table and without a dynamic table, whose capacity the engine announces as 0, so no stream of the encoder or the decoder ever carries an instruction. The encoder writes static entries and literals without Huffman coding, and the decoder reads every representation that needs no dynamic table, the Huffman coded strings included, and treats its bytes as hostile.
class Qpack final {
  public:
    // A field section that the decoder refuses, which fails the stream with the error `QPACK_DECOMPRESSION_FAILED`. The problem is a value for the code that checks it.
    class Error final : public std::invalid_argument {
      public:
        enum class Problem : std::uint8_t {
            Truncated,
            Integer,
            DynamicTable,
            StaticIndex,
            Huffman,
            Size,
        };

        explicit Error(Problem value);

        [[nodiscard]] Problem getProblem() const noexcept {
            return problem;
        }

      private:
        Problem problem;
    };

    struct Field {
        std::string name;
        std::string value;
    };

    // The error code of HTTP/3 for a field section that does not decode.
    static constexpr std::uint64_t kDecompressionFailed = 0x200;
    // The size that a field takes in a field section, its name and value with 32 bytes more, as the limit of the size of a field section counts it.
    static constexpr std::size_t kFieldOverhead = 32;

    // Writes the field section of the fields, an empty prefix and one representation for each field.
    static void encode(std::vector<std::byte>& output, std::span<const Field> fields);

    // Reads a field section into `fields`, which it clears first, and throws `Error` for one that needs a dynamic table, is damaged or holds more than `maxSize` bytes as the limit counts them.
    static void decode(std::span<const std::byte> section, std::vector<Field>& fields, std::size_t maxSize);

  private:
    struct StaticEntry {
        std::string_view name;
        std::string_view value;
    };

    class Reader;

    static constexpr std::size_t kStaticTableSize = 99;
    static constexpr std::size_t kHuffmanSymbols = 257;
    static constexpr std::size_t kHuffmanLongest = 30;
    static constexpr std::uint16_t kHuffmanEnd = 256;

    static void writeInteger(std::vector<std::byte>& output, std::uint8_t first, unsigned prefix, std::uint64_t value);
    static void writeString(std::vector<std::byte>& output, std::uint8_t first, unsigned prefix, std::string_view text);
    [[nodiscard]] static std::string decodeHuffman(std::span<const std::byte> bytes);
    [[nodiscard]] static const StaticEntry& getStaticEntry(std::uint64_t index);

    static const std::array<StaticEntry, kStaticTableSize> kStaticTable;
    // The canonical Huffman code of HPACK, which QPACK shares: how many codes each length holds, and the symbols in the order of their codes.
    static const std::array<std::uint16_t, kHuffmanLongest + 1> kHuffmanCounts;
    static const std::array<std::uint16_t, kHuffmanSymbols> kHuffmanOrder;
};

} // namespace haylen::net
