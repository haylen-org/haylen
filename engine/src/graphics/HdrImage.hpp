#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace haylen::graphics {

// The linear light of an image of high dynamic range, from a Radiance `.hdr` file or from the light of another format that a tool read, as four floats for each pixel, which a texture holds as half floats with mip levels that average the light.
class HdrImage final {
  public:
    // Keeps the light of the pixels from the top row, four floats for each pixel, which the caller sized for the columns and rows.
    HdrImage(int columns, int rows, std::vector<float> light) noexcept : pixels(std::move(light)), width(columns), height(rows) {}

    // Tells whether the data starts with the signature of a Radiance file.
    [[nodiscard]] static bool isHdr(std::span<const std::uint8_t> encoded) noexcept;

    // The size of the image that the header of a file declares.
    struct Size {
        int width = 0;
        int height = 0;
    };

    // Reads the size that the header of a Radiance file declares, without decoding a pixel. Throws `std::runtime_error` for a header that does not read or declares no pixels, with the name of the file in the message when the data comes from one.
    [[nodiscard]] static Size measure(std::span<const std::uint8_t> encoded, std::string_view file = {});

    // Decodes the data, checking the size its header declares and that the data holds at least the bytes of that many pixels before it allocates a pixel. Throws `std::runtime_error` for data that is damaged or declares a side longer than the largest side, with the name of the file in the message when the data comes from one.
    [[nodiscard]] static HdrImage decode(std::span<const std::uint8_t> encoded, int maxSide, std::string_view file = {});

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }

    // Hands over the light of the pixels, which the image no longer holds.
    [[nodiscard]] std::vector<float> takeLight() && noexcept {
        return std::move(pixels);
    }

    // The half floats of each mip level from the largest, four for each pixel, down to one pixel when the texture keeps mipmaps. Light past the largest half float, 65504, keeps that value, the brightest that the texture holds, as a value below its negative keeps the negative.
    [[nodiscard]] std::vector<std::vector<std::uint16_t>> toHalfLevels(bool mipmaps) const;

    // The next smaller mip level of four floats for each pixel, half the columns and rows, each pixel the average of the two by two pixels under it, with the last row or column repeating where a side is odd.
    [[nodiscard]] static std::vector<float> halve(std::span<const float> level, int columns, int rows);

  private:
    // The bytes of a file and the place in them that the reader reached.
    struct Reader {
        std::span<const std::uint8_t> bytes;
        std::size_t offset = 0;
    };

    // Reads the header of a file up to its first row, which the reader then reaches.
    [[nodiscard]] static Size readHeader(Reader& reader, std::span<const std::uint8_t> encoded, std::string_view file);

    [[nodiscard]] static std::string readLine(Reader& reader, const std::string& damaged);
    [[nodiscard]] static bool readRunLengthRow(Reader& reader, std::span<std::uint8_t> row, int columns, const std::string& damaged);
    [[nodiscard]] static std::size_t getSmallestRow(int columns) noexcept;
    [[nodiscard]] static std::vector<std::uint16_t> toHalves(std::span<const float> level);
    [[nodiscard]] static std::string describe(std::string_view file);

    // The longest line of the header that the reader takes, far past the lines that Radiance writes.
    static constexpr std::size_t kMaxLine = 4096;

    std::vector<float> pixels;
    int width = 0;
    int height = 0;
};

} // namespace haylen::graphics
