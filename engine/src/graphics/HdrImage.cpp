#include "graphics/HdrImage.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <system_error>

#include "math/HalfFloat.hpp"

namespace haylen::graphics {

bool HdrImage::isHdr(std::span<const std::uint8_t> encoded) noexcept {
    const auto starts = [encoded](std::string_view signature) { return encoded.size() >= signature.size() && std::memcmp(encoded.data(), signature.data(), signature.size()) == 0; };
    return starts("#?RADIANCE\n") || starts("#?RGBE\n");
}

HdrImage::Size HdrImage::measure(std::span<const std::uint8_t> encoded, std::string_view file) {
    Reader reader{.bytes = encoded};
    return readHeader(reader, encoded, file);
}

// A Radiance file is a header of lines up to an empty one, the line of its size, rows from the top with columns from the left, and the rows, each flat or run-length encoded one channel after another. Each pixel holds a mantissa for red, green and blue and the exponent they share.
HdrImage HdrImage::decode(std::span<const std::uint8_t> encoded, int maxSide, std::string_view file) {
    Reader reader{.bytes = encoded};
    const Size header = readHeader(reader, encoded, file);
    const int columns = header.width;
    const int rows = header.height;
    if (columns > maxSide || rows > maxSide) {
        throw std::runtime_error(describe(file) + " of " + std::to_string(columns) + " by " + std::to_string(rows) + " pixels cannot be decoded. The image may have from 1 to " + std::to_string(maxSide) + " pixels on a side.");
    }

    const std::string damaged = describe(file) + " is damaged: its pixels do not decode as the Radiance image of " + std::to_string(columns) + " by " + std::to_string(rows) + " pixels that its header declares.";
    if (encoded.size() - reader.offset < getSmallestRow(columns) * static_cast<std::size_t>(rows)) {
        throw std::runtime_error(damaged);
    }

    std::vector<std::uint8_t> row(static_cast<std::size_t>(columns) * 4U);
    std::vector<float> light(row.size() * static_cast<std::size_t>(rows));
    for (int y = 0; y < rows; ++y) {
        if (!readRunLengthRow(reader, row, columns, damaged)) {
            const std::size_t bytes = row.size();
            if (encoded.size() - reader.offset < bytes) {
                throw std::runtime_error(damaged);
            }

            std::memcpy(row.data(), encoded.data() + reader.offset, bytes);
            reader.offset += bytes;
        }

        float* out = &light[static_cast<std::size_t>(y) * row.size()];
        for (std::size_t pixel = 0; pixel < row.size(); pixel += 4) {
            const int exponent = row[pixel + 3];
            const float scale = exponent == 0 ? 0.0F : std::ldexp(1.0F, exponent - 136);
            out[pixel] = static_cast<float>(row[pixel]) * scale;
            out[pixel + 1] = static_cast<float>(row[pixel + 1]) * scale;
            out[pixel + 2] = static_cast<float>(row[pixel + 2]) * scale;
            out[pixel + 3] = 1.0F;
        }
    }

    return {columns, rows, std::move(light)};
}

// A line ends at its newline, which it leaves out, and a line past the longest one or past the end of the data is damaged.
// Only the size of rows from the top with columns from the left is read, the one that every tool writes.
HdrImage::Size HdrImage::readHeader(Reader& reader, std::span<const std::uint8_t> encoded, std::string_view file) {
    const std::string notRadiance = describe(file) + " is damaged, or it is not a Radiance \".hdr\" file.";
    if (!isHdr(encoded)) {
        throw std::runtime_error(notRadiance);
    }

    for (std::string line = readLine(reader, notRadiance); !line.empty(); line = readLine(reader, notRadiance)) {
        if (line.starts_with("FORMAT=") && line != "FORMAT=32-bit_rle_rgbe") {
            throw std::runtime_error(describe(file) + " holds its colors as XYZ, while Haylen reads the RGB colors of Radiance files. Save it with RGB colors.");
        }
    }

    const std::string size = readLine(reader, notRadiance);
    int rows = 0;
    int columns = 0;
    const char* end = size.data() + size.size();
    const std::from_chars_result readRows = size.starts_with("-Y ") ? std::from_chars(size.data() + 3, end, rows) : std::from_chars_result{nullptr, std::errc::invalid_argument};
    const std::string_view rest = readRows.ec == std::errc() ? std::string_view(readRows.ptr, end) : std::string_view();
    const std::from_chars_result readColumns = rest.starts_with(" +X ") ? std::from_chars(rest.data() + 4, end, columns) : std::from_chars_result{nullptr, std::errc::invalid_argument};
    if (readColumns.ec != std::errc() || readColumns.ptr != end) {
        throw std::runtime_error(notRadiance);
    }

    if (columns < 1 || rows < 1) {
        throw std::runtime_error(describe(file) + " of " + std::to_string(columns) + " by " + std::to_string(rows) + " pixels has no pixels to decode.");
    }

    return {.width = columns, .height = rows};
}

std::string HdrImage::readLine(Reader& reader, const std::string& damaged) {
    const std::span<const std::uint8_t> rest = reader.bytes.subspan(reader.offset, std::min(reader.bytes.size() - reader.offset, kMaxLine));
    const auto newline = std::ranges::find(rest, static_cast<std::uint8_t>('\n'));
    if (newline == rest.end()) {
        throw std::runtime_error(damaged);
    }

    std::string line(rest.begin(), newline);
    reader.offset += line.size() + 1;
    return line;
}

// A row of 8 to 32767 columns that starts with 2, 2 and its width holds each channel in runs: a count past 128 repeats the next byte that count less 128 times, and any other count above 0 copies that many bytes. A row that does not start so is flat.
bool HdrImage::readRunLengthRow(Reader& reader, std::span<std::uint8_t> row, int columns, const std::string& damaged) {
    const std::span<const std::uint8_t> bytes = reader.bytes;
    std::size_t offset = reader.offset;
    if (columns < 8 || columns > 0x7FFF || bytes.size() - offset < 4 || bytes[offset] != 2 || bytes[offset + 1] != 2 || ((bytes[offset + 2] << 8U) | bytes[offset + 3]) != columns) {
        return false;
    }

    offset += 4;
    const auto width = static_cast<std::size_t>(columns);
    for (std::size_t channel = 0; channel < 4; ++channel) {
        for (std::size_t column = 0; column < width;) {
            if (offset >= bytes.size()) {
                throw std::runtime_error(damaged);
            }

            const std::size_t count = bytes[offset++];
            const bool repeats = count > 128;
            const std::size_t length = repeats ? count - 128 : count;
            const std::size_t taken = repeats ? 1 : length;
            if (length == 0 || length > width - column || bytes.size() - offset < taken) {
                throw std::runtime_error(damaged);
            }

            for (std::size_t index = 0; index < length; ++index) {
                row[(column + index) * 4U + channel] = bytes[offset + (repeats ? 0 : index)];
            }

            offset += taken;
            column += length;
        }
    }

    reader.offset = offset;
    return true;
}

// The fewest bytes that a row of the width can take: a flat row holds four bytes for each pixel, and a run-length encoded row its four bytes of start and, for each channel, a run of two bytes for every 127 pixels.
std::size_t HdrImage::getSmallestRow(int columns) noexcept {
    const auto width = static_cast<std::size_t>(columns);
    if (columns < 8 || columns > 0x7FFF) {
        return width * 4U;
    }

    return 4U + 4U * 2U * ((width + 126U) / 127U);
}

std::vector<std::vector<std::uint16_t>> HdrImage::toHalfLevels(bool mipmaps) const {
    std::vector<std::vector<std::uint16_t>> levels;
    levels.push_back(toHalves(pixels));
    if (!mipmaps) {
        return levels;
    }

    std::vector<float> level = pixels;
    int columns = width;
    int rows = height;
    while (columns > 1 || rows > 1) {
        level = halve(level, columns, rows);
        columns = std::max(1, columns / 2);
        rows = std::max(1, rows / 2);
        levels.push_back(toHalves(level));
    }

    return levels;
}

// Each pixel of the smaller level averages the light of the two by two pixels under it, the last row or column repeating where a side is odd.
std::vector<float> HdrImage::halve(std::span<const float> level, int columns, int rows) {
    const int halfColumns = std::max(1, columns / 2);
    const int halfRows = std::max(1, rows / 2);
    std::vector<float> result(static_cast<std::size_t>(halfColumns) * static_cast<std::size_t>(halfRows) * 4U);
    for (int row = 0; row < halfRows; ++row) {
        for (int column = 0; column < halfColumns; ++column) {
            float* out = &result[(static_cast<std::size_t>(row) * static_cast<std::size_t>(halfColumns) + static_cast<std::size_t>(column)) * 4U];
            for (int dy = 0; dy < 2; ++dy) {
                for (int dx = 0; dx < 2; ++dx) {
                    const int x = std::min(column * 2 + dx, columns - 1);
                    const int y = std::min(row * 2 + dy, rows - 1);
                    const float* in = &level[(static_cast<std::size_t>(y) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(x)) * 4U];
                    for (std::size_t channel = 0; channel < 4; ++channel) {
                        out[channel] += in[channel] * 0.25F;
                    }
                }
            }
        }
    }

    return result;
}

std::vector<std::uint16_t> HdrImage::toHalves(std::span<const float> level) {
    std::vector<std::uint16_t> halves(level.size());
    for (std::size_t index = 0; index < level.size(); ++index) {
        halves[index] = math::HalfFloat::fromFloat(std::clamp(level[index], -math::HalfFloat::kLargest, math::HalfFloat::kLargest));
    }

    return halves;
}

std::string HdrImage::describe(std::string_view file) {
    return file.empty() ? std::string("The image") : "The image \"" + std::string(file) + "\"";
}

} // namespace haylen::graphics
