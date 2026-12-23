#include "graphics/ExrWriter.hpp"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <bit>
#include <stdexcept>
#include <utility>

#include "math/HalfFloat.hpp"

namespace haylen::graphics {

// The file holds the header, a table with the offset of every block and the blocks from the top row, each with its first row and the length of its bytes in front of them.
std::vector<std::uint8_t> ExrWriter::write(int width, int height, std::span<const float> light, Precision precision) {
    const auto columns = static_cast<std::size_t>(std::max(width, 0));
    const auto rows = static_cast<std::size_t>(std::max(height, 0));
    if (columns == 0 || rows == 0 || light.size() != columns * rows * kChannels) {
        throw std::invalid_argument("An OpenEXR image needs a size of at least one pixel and four values for each pixel.");
    }

    std::vector<std::uint8_t> bytes = writeHeader(width, height, precision);
    const std::size_t table = bytes.size();
    const int blocks = (height + kBlockRows - 1) / kBlockRows;
    bytes.resize(table + static_cast<std::size_t>(blocks) * sizeof(std::uint64_t));

    const std::size_t rowValues = columns * kChannels;
    for (int block = 0; block < blocks; ++block) {
        const int firstRow = block * kBlockRows;
        const auto blockRows = static_cast<std::size_t>(std::min(kBlockRows, height - firstRow));
        const std::vector<std::uint8_t> packed = compress(packRows(light.subspan(static_cast<std::size_t>(firstRow) * rowValues, blockRows * rowValues), columns, precision));

        const std::uint64_t offset = bytes.size();
        for (std::size_t index = 0; index < sizeof(offset); ++index) {
            bytes[table + static_cast<std::size_t>(block) * sizeof(offset) + index] = static_cast<std::uint8_t>((offset >> (8U * index)) & 0xFFU);
        }

        appendWord(bytes, static_cast<std::uint32_t>(firstRow));
        appendWord(bytes, static_cast<std::uint32_t>(packed.size()));
        bytes.insert(bytes.end(), packed.begin(), packed.end());
    }

    return bytes;
}

// The header names the attributes that every OpenEXR file needs, and a file without chromaticities holds the primaries of sRGB.
std::vector<std::uint8_t> ExrWriter::writeHeader(int width, int height, Precision precision) {
    static constexpr std::uint32_t kSignature = 0x01312F76;
    static constexpr std::uint32_t kVersion = 2;
    static constexpr std::uint8_t kZip = 3;

    std::vector<std::uint8_t> bytes;
    appendWord(bytes, kSignature);
    appendWord(bytes, kVersion);

    // Each channel names its type, that it holds linear values, and that it samples every column and row.
    std::vector<std::uint8_t> channels;
    for (const std::string_view name : {"A", "B", "G", "R"}) {
        appendText(channels, name);
        appendWord(channels, precision == Precision::Half ? 1U : 2U);
        appendWord(channels, 0);
        appendWord(channels, 1);
        appendWord(channels, 1);
    }
    channels.push_back(0);
    appendAttribute(bytes, "channels", "chlist", channels);
    appendAttribute(bytes, "compression", "compression", std::array{kZip});

    std::vector<std::uint8_t> window;
    for (const int edge : {0, 0, width - 1, height - 1}) {
        appendWord(window, static_cast<std::uint32_t>(edge));
    }
    appendAttribute(bytes, "dataWindow", "box2i", window);
    appendAttribute(bytes, "displayWindow", "box2i", window);
    appendAttribute(bytes, "lineOrder", "lineOrder", std::array{std::uint8_t{0}});

    std::vector<std::uint8_t> one;
    appendWord(one, std::bit_cast<std::uint32_t>(1.0F));
    appendAttribute(bytes, "pixelAspectRatio", "float", one);
    appendAttribute(bytes, "screenWindowCenter", "v2f", std::array<std::uint8_t, 8>{});
    appendAttribute(bytes, "screenWindowWidth", "float", one);
    bytes.push_back(0);
    return bytes;
}

// Every row holds the values of one channel after another in the order of their names, from the alpha through the blue and the green to the red.
std::vector<std::uint8_t> ExrWriter::packRows(std::span<const float> rows, std::size_t columns, Precision precision) {
    const std::size_t valueBytes = precision == Precision::Half ? 2 : 4;
    std::vector<std::uint8_t> bytes;
    bytes.reserve(rows.size() * valueBytes);
    for (std::size_t row = 0; row < rows.size(); row += columns * kChannels) {
        for (std::size_t channel = kChannels; channel-- > 0;) {
            for (std::size_t column = 0; column < columns; ++column) {
                const float value = rows[row + column * kChannels + channel];
                if (precision == Precision::Float) {
                    appendWord(bytes, std::bit_cast<std::uint32_t>(value));
                    continue;
                }

                const std::uint16_t half = math::HalfFloat::fromAnyFloat(value);
                bytes.push_back(static_cast<std::uint8_t>(half & 0xFFU));
                bytes.push_back(static_cast<std::uint8_t>(half >> 8U));
            }
        }
    }

    return bytes;
}

// The compression ZIP puts the even bytes before the odd ones, keeps the difference of each byte to the one before it, moved by 128, and deflates them. A block that does not shrink stays as it is, which its length tells.
std::vector<std::uint8_t> ExrWriter::compress(std::vector<std::uint8_t> plain) {
    std::vector<std::uint8_t> ordered(plain.size());
    const std::size_t half = (plain.size() + 1) / 2;
    for (std::size_t index = 0; index < plain.size(); ++index) {
        ordered[index / 2 + (index % 2 == 0 ? 0 : half)] = plain[index];
    }

    std::uint8_t previous = ordered.front();
    for (std::size_t index = 1; index < ordered.size(); ++index) {
        const std::uint8_t value = std::exchange(ordered[index], static_cast<std::uint8_t>(ordered[index] - previous + 128));
        previous = value;
    }

    uLongf size = compressBound(static_cast<uLong>(ordered.size()));
    std::vector<std::uint8_t> deflated(size);
    if (compress2(deflated.data(), &size, ordered.data(), static_cast<uLong>(ordered.size()), kDeflateLevel) != Z_OK) {
        throw std::runtime_error("The rows of an OpenEXR image could not be compressed.");
    }

    if (size >= plain.size()) {
        return plain;
    }

    deflated.resize(size);
    return deflated;
}

void ExrWriter::appendAttribute(std::vector<std::uint8_t>& bytes, std::string_view name, std::string_view type, std::span<const std::uint8_t> value) {
    appendText(bytes, name);
    appendText(bytes, type);
    appendWord(bytes, static_cast<std::uint32_t>(value.size()));
    bytes.insert(bytes.end(), value.begin(), value.end());
}

void ExrWriter::appendText(std::vector<std::uint8_t>& bytes, std::string_view text) {
    bytes.insert(bytes.end(), text.begin(), text.end());
    bytes.push_back(0);
}

void ExrWriter::appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (std::uint32_t shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

} // namespace haylen::graphics
