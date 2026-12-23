#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace haylen::graphics {

// Writes the OpenEXR file of an image of linear light with the primaries of sRGB: one part of scanlines with the channels `A`, `B`, `G` and `R`, compressed without loss in the blocks of 16 rows that the compression ZIP of the format has, which every program that reads OpenEXR opens.
class ExrWriter final {
  public:
    // The floats of the channels: half floats, which most images of light take, or the whole floats of data.
    enum class Precision : std::uint8_t {
        Half,
        Float,
    };

    // The light holds red, green, blue and alpha for each pixel with the top row first, and its colors are multiplied by their alpha, as OpenEXR keeps them. Throws `std::invalid_argument` for light that does not fill the size.
    [[nodiscard]] static std::vector<std::uint8_t> write(int width, int height, std::span<const float> light, Precision precision);

  private:
    static constexpr std::size_t kChannels = 4;

    // The rows that one block of the compression ZIP holds, and the level of DEFLATE that writes them, which keeps most of what a slower one gains.
    static constexpr int kBlockRows = 16;
    static constexpr int kDeflateLevel = 4;

    [[nodiscard]] static std::vector<std::uint8_t> writeHeader(int width, int height, Precision precision);
    [[nodiscard]] static std::vector<std::uint8_t> packRows(std::span<const float> rows, std::size_t columns, Precision precision);
    [[nodiscard]] static std::vector<std::uint8_t> compress(std::vector<std::uint8_t> plain);
    static void appendAttribute(std::vector<std::uint8_t>& bytes, std::string_view name, std::string_view type, std::span<const std::uint8_t> value);
    static void appendText(std::vector<std::uint8_t>& bytes, std::string_view text);
    static void appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value);
};

} // namespace haylen::graphics
