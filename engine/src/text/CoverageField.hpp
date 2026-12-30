#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include <hb-raster.h>
#include <hb.h>

namespace haylen::text {

class FontFile;
struct DistanceField;

// Makes the distance field of a glyph from the pixels that its outline covers instead of from the outline, in a time that follows the size of the glyph and hardly its strokes. The edge lies about a tenth of a pixel from the exact one, and at most a quarter of a pixel at the corners. It keeps its buffers between glyphs, so each thread takes one of its own.
class CoverageField final {
  public:
    CoverageField();
    ~CoverageField();

    CoverageField(const CoverageField&) = delete;
    CoverageField& operator=(const CoverageField&) = delete;

    // Writes the distances of a glyph at a scale in pixels per font unit into the rows of an image, whose first pixel is the top left corner of the box that `DistanceField::measure` gave the glyph.
    void write(const FontFile& font, std::uint32_t glyph, float scale, int spread, const DistanceField& box, std::span<std::uint16_t> image, int rowPixels);

  private:
    // The row of a column without an edge pixel, which lies out of the reach of every pixel.
    static constexpr int kNone = -(1 << 24);

    // The coverage of a pixel that the glyph covers whole, and the least of one whose middle lies inside.
    static constexpr std::uint8_t kWhole = 255;
    static constexpr std::uint8_t kHalf = 128;

    // How many pixels of a row the search for the nearest edge pixel takes together.
    static constexpr std::size_t kBlock = 16;

    // The columns around the nearest edge pixel that a pixel measures its way to.
    static constexpr std::size_t kSides = 3;

    // More than the half of a field that the farthest distance takes, for a pixel out of the reach of every edge.
    static constexpr float kFarAway = 1.0F;

    [[nodiscard]] std::size_t getIndex(int x, int y) const noexcept {
        return (static_cast<std::size_t>(y) * static_cast<std::size_t>(width)) + static_cast<std::size_t>(x);
    }
    // Keeps the square roots of the squared distances up to the reach in pixels, past which a pixel lies out of the spread, and one longer way for every distance past it.
    void measureWays(int pixels);
    void cover(const FontFile& font, std::uint32_t glyph, float scale, const DistanceField& box);
    void findEdges();
    // Returns how far the edge lies from the middle of a pixel that it crosses or touches, positive when the middle is inside, as the slope of the coverage around the pixel turns the edge.
    [[nodiscard]] float measureEdge(std::size_t index) const;
    // Finds the nearest edge pixel of each pixel in its own column.
    void sweepColumns();
    // Finds the column of the nearest edge pixel of each pixel of a row, and returns whether any lies within the spread.
    void findNearest(int row);
    // Reads the ways of the pixels of a row to the three columns around their nearest edge pixel, and the way of each from its middle to the edge.
    void gatherWays(int row);
    void writeRow(int row, float spread, std::span<std::uint16_t> image) const;

    std::unique_ptr<hb_raster_draw_t, decltype(&hb_raster_draw_destroy)> raster;
    int width = 0;
    int height = 0;
    int reach = 0;
    int farthest = 0;
    std::vector<float> ways;
    std::vector<std::uint8_t> coverage;

    // Which pixels of the row that `findEdges` works on the edge crosses or touches.
    std::vector<std::uint8_t> marks;

    // The distance from the middle of each edge pixel to the edge, and the row of the edge pixel nearest to each pixel in its column, or `kNone` for a column without one.
    std::vector<float> edges;
    std::vector<int> nearestRows;

    // The row that `findNearest` works on: the squared distance of each column down or up to its nearest edge pixel, with the reach on both sides, and of each pixel the squared distance to its nearest edge pixel and the columns between them.
    std::vector<int> rises;
    std::vector<int> squares;
    std::vector<int> nearestColumns;

    // The way from the middle of the edge pixel of each column of the row to the edge, with one empty column on both sides, and what `gatherWays` reads for each pixel.
    std::vector<float> borders;
    std::array<std::vector<float>, kSides> sideWays;
    std::array<std::vector<float>, kSides> sideBorders;
};

} // namespace haylen::text
