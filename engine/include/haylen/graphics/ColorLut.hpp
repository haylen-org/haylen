#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {

class Image;

// A table of colors in three dimensions that grades the colors of a screen, as the tools of color grading export it: a `.cube` file of Adobe and DaVinci Resolve, a `.3dl` file of Autodesk, or a strip of tiles in an image, one tile for each step of blue from left to right, whose columns step red from the left and whose rows step green from the top. The table takes a color of the screen from 0 to 1 to a graded color, between its steps by blending the eight steps around it, so a `.cube` file whose domain is not 0 to 1, a table for light rather than for the colors of a screen, does not read. The readers treat their bytes as hostile and throw `std::invalid_argument` with a sentence that names the file for a table they cannot read.
class ColorLut final {
  public:
    // The fewest and the most steps on each axis, which keeps the largest table at 16 megabytes on the GPU.
    static constexpr int kMinSize = 2;
    static constexpr int kMaxSize = 128;

    // Reads a table in text by what the file holds, a `.cube` table from its keywords or a `.3dl` table from its numbers, or answers nothing for a file that is neither, such as the image of a strip.
    [[nodiscard]] static std::optional<ColorLut> parse(std::span<const std::uint8_t> bytes, std::string_view name);
    [[nodiscard]] static ColorLut parseCube(std::span<const std::uint8_t> bytes, std::string_view name);
    [[nodiscard]] static ColorLut parse3dl(std::span<const std::uint8_t> bytes, std::string_view name);
    [[nodiscard]] static ColorLut fromStrip(const Image& image, std::string_view name);

    // A table of the size whose every step keeps its color, which grades nothing.
    [[nodiscard]] static ColorLut identity(int size);

    [[nodiscard]] int getSize() const noexcept {
        return size;
    }

    // The graded colors of every step, red changing fastest, then green, then blue.
    [[nodiscard]] std::span<const math::Vec3> getColors() const noexcept {
        return colors;
    }

    // The graded color of a color, blended between the eight steps around it, with the color clamped to 0 to 1.
    [[nodiscard]] math::Vec3 sample(math::Vec3 color) const noexcept;

    // The steps as texels of half floats with an alpha of 1, red fastest, for a volume texture of the size on each axis.
    [[nodiscard]] std::vector<std::byte> toHalfTexels() const;

  private:
    static constexpr std::array<std::string_view, 6> kCubeKeywords{"TITLE", "LUT_3D_SIZE", "LUT_1D_SIZE", "DOMAIN_MIN", "DOMAIN_MAX", "LUT_3D_INPUT_RANGE"};

    ColorLut(int steps, std::vector<math::Vec3> values);

    // The first line of a file that is no comment and not empty, trimmed, or an empty text.
    [[nodiscard]] static std::string_view findFirstLine(std::span<const std::uint8_t> bytes) noexcept;

    // Takes the comment and the blanks around a line away.
    [[nodiscard]] static std::string_view trim(std::string_view line) noexcept;

    // The lines of a text file without their comments, trimmed, and the numbers of a line.
    [[nodiscard]] static std::vector<std::string_view> readLines(std::span<const std::uint8_t> bytes, std::string_view name);
    [[nodiscard]] static std::vector<float> readNumbers(std::string_view line, std::string_view name);
    static void checkSize(long long steps, std::string_view name);

    int size = 0;
    std::vector<math::Vec3> colors;
};

} // namespace haylen::graphics
