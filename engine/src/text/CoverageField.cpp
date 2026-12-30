#include "text/CoverageField.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <new>

#include "math/HalfFloat.hpp"
#include "text/DistanceField.hpp"
#include "text/FontFile.hpp"

namespace haylen::text {

CoverageField::CoverageField() : raster(hb_raster_draw_create_or_fail(), &hb_raster_draw_destroy) {
    if (!raster) {
        throw std::bad_alloc();
    }
}

CoverageField::~CoverageField() = default;

void CoverageField::write(const FontFile& font, std::uint32_t glyph, float scale, int spread, const DistanceField& box, std::span<std::uint16_t> image, int rowPixels) {
    width = box.width;
    height = box.height;
    measureWays(spread + 1);
    cover(font, glyph, scale, box);
    findEdges();
    sweepColumns();
    for (int y = 0; y < height; ++y) {
        findNearest(y);
        gatherWays(y);
        writeRow(y, static_cast<float>(spread), image.subspan(static_cast<std::size_t>(y) * static_cast<std::size_t>(rowPixels), static_cast<std::size_t>(width)));
    }
}

// The edge pixels beside the nearest one may lie nearer to the edge, so each pixel takes the ways to the three columns around it, with the way from the middle of each edge pixel to the edge. A column out of reach has a way longer than the spread. The columns past both ends hold no edge pixel.
void CoverageField::gatherWays(int row) {
    const std::size_t across = static_cast<std::size_t>(width);
    const std::size_t ahead = static_cast<std::size_t>(reach);
    borders.assign(across + 2, 0.0F);
    for (std::size_t column = 0; column < across; ++column) {
        if (rises[column + ahead] <= farthest) {
            borders[column + 1] = edges[getIndex(static_cast<int>(column), nearestRows[getIndex(static_cast<int>(column), row)])];
        }
    }

    for (std::size_t side = 0; side < kSides; ++side) {
        sideWays[side].resize(across);
        sideBorders[side].resize(across);
        const int beside = static_cast<int>(side) - 1;
        for (std::size_t x = 0; x < across; ++x) {
            const int offset = nearestColumns[x] + beside;
            const std::ptrdiff_t column = static_cast<std::ptrdiff_t>(x) + offset;
            const int square = (offset * offset) + rises[static_cast<std::size_t>(column + reach)];
            sideWays[side][x] = ways[static_cast<std::size_t>(std::min(square, farthest + 1))];
            sideBorders[side][x] = borders[static_cast<std::size_t>(column + 1)];
        }
    }
}

// A pixel lies as far from the edge as the way to an edge pixel and then the way from the middle of that pixel to the edge, and the nearest of its three edge pixels counts. No step branches, so several pixels take theirs at once.
void CoverageField::writeRow(int row, float spread, std::span<std::uint16_t> image) const {
    const float share = 0.5F / spread;
    const std::uint8_t* covered = coverage.data() + getIndex(0, row);
    const int* nearest = squares.data();
    const float* before = sideWays[0].data();
    const float* middle = sideWays[1].data();
    const float* after = sideWays[2].data();
    const float* beforeBorder = sideBorders[0].data();
    const float* middleBorder = sideBorders[1].data();
    const float* afterBorder = sideBorders[2].data();
    std::uint16_t* out = image.data();
    for (std::size_t x = 0; x < image.size(); ++x) {
        const float side = covered[x] >= kHalf ? 1.0F : -1.0F;
        float away = std::min(spread, before[x] + (side * beforeBorder[x]));
        away = std::min(away, middle[x] + (side * middleBorder[x]));
        away = std::min(away, after[x] + (side * afterBorder[x]));
        const float distance = nearest[x] > farthest ? side * kFarAway : side * away * share;
        out[x] = math::HalfFloat::fromFloat(std::clamp(0.5F + distance, 0.0F, 1.0F));
    }
}

void CoverageField::measureWays(int pixels) {
    if (reach == pixels) {
        return;
    }

    reach = pixels;
    farthest = reach * reach;
    ways.resize(static_cast<std::size_t>(farthest) + 2);
    for (std::size_t square = 0; square < ways.size(); ++square) {
        ways[square] = std::sqrt(static_cast<float>(square));
    }

    ways.back() = static_cast<float>(reach + 1);
}

// HarfBuzz rasterizes with y pointing up, in rows from the bottom, and fills contours that overlap whole.
void CoverageField::cover(const FontFile& font, std::uint32_t glyph, float scale, const DistanceField& box) {
    const hb_raster_extents_t extents{.x_origin = box.offsetX, .y_origin = -(box.offsetY + height), .width = static_cast<unsigned int>(width), .height = static_cast<unsigned int>(height), .stride = 0};
    hb_raster_draw_set_transform(raster.get(), scale, 0.0F, 0.0F, scale, 0.0F, 0.0F);
    hb_raster_draw_set_extents(raster.get(), &extents);
    hb_raster_draw_glyph(raster.get(), &font.getFont(), glyph);
    hb_raster_image_t* image = hb_raster_draw_render(raster.get());
    if (image == nullptr) {
        throw std::bad_alloc();
    }

    hb_raster_extents_t rendered{};
    hb_raster_image_get_extents(image, &rendered);
    const std::span<const std::uint8_t> rows(hb_raster_image_get_buffer(image), static_cast<std::size_t>(rendered.stride) * rendered.height);
    coverage.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    for (int y = 0; y < height; ++y) {
        const std::span<const std::uint8_t> row = rows.subspan(static_cast<std::size_t>(height - 1 - y) * rendered.stride, static_cast<std::size_t>(width));
        std::ranges::copy(row, coverage.begin() + static_cast<std::ptrdiff_t>(getIndex(0, y)));
    }

    hb_raster_draw_recycle_image(raster.get(), image);
}

// The edge crosses a pixel that the glyph covers in part, and runs between a pixel that it covers whole and an empty one beside it. The spread keeps the outermost pixels of the box empty. The pixels of a row are marked without a branch, so several take their marks at once.
void CoverageField::findEdges() {
    const std::size_t across = static_cast<std::size_t>(width);
    edges.resize(coverage.size());
    nearestRows.assign(coverage.size(), kNone);
    marks.resize(across);
    for (int y = 1; y < height - 1; ++y) {
        const std::uint8_t* middle = coverage.data() + getIndex(0, y);
        const std::uint8_t* above = middle - across;
        const std::uint8_t* below = middle + across;
        for (std::size_t x = 1; x + 1 < across; ++x) {
            const std::uint8_t least = std::min({middle[x - 1], middle[x + 1], above[x], below[x]});
            const std::uint8_t most = std::max({middle[x - 1], middle[x + 1], above[x], below[x]});
            const bool part = (middle[x] != 0) & (middle[x] != kWhole);
            const bool beside = ((middle[x] == 0) & (most == kWhole)) | ((middle[x] == kWhole) & (least == 0));
            marks[x] = static_cast<std::uint8_t>(part | beside);
        }

        for (std::size_t x = 1; x + 1 < across; ++x) {
            if (marks[x] != 0) {
                const std::size_t index = getIndex(0, y) + x;
                edges[index] = measureEdge(index);
                nearestRows[index] = y;
            }
        }
    }
}

// A straight edge across the pixel covers it as much as its slope and its place say, which gives its place from the coverage.
float CoverageField::measureEdge(std::size_t index) const {
    const std::size_t across = static_cast<std::size_t>(width);
    const float covered = static_cast<float>(coverage[index]) / static_cast<float>(kWhole);
    const auto side = [this](std::size_t before, std::size_t middle, std::size_t after) { return coverage[before] + (2 * coverage[middle]) + coverage[after]; };
    const auto slopeX = static_cast<float>(std::abs(side(index + 1 - across, index + 1, index + 1 + across) - side(index - 1 - across, index - 1, index - 1 + across)));
    const auto slopeY = static_cast<float>(std::abs(side(index + across - 1, index + across, index + across + 1) - side(index - across - 1, index - across, index - across + 1)));
    const float length = std::sqrt((slopeX * slopeX) + (slopeY * slopeY));
    if (length == 0.0F) {
        return covered - 0.5F;
    }

    const float steep = std::max(slopeX, slopeY) / length;
    const float flat = std::min(slopeX, slopeY) / length;
    const float corner = 0.5F * flat / steep;
    const float less = std::min(covered, 1.0F - covered);
    const float distance = less < corner ? (0.5F * (steep + flat)) - std::sqrt(2.0F * steep * flat * less) : (0.5F - less) * steep;
    return covered < 0.5F ? -distance : distance;
}

// Every row takes the edge pixels that the row above it knows and then those that the row below it knows.
void CoverageField::sweepColumns() {
    const std::size_t across = static_cast<std::size_t>(width);
    for (std::size_t index = across; index < nearestRows.size(); ++index) {
        const int above = nearestRows[index - across];
        const int own = nearestRows[index];
        nearestRows[index] = own == kNone ? above : own;
    }

    for (int y = height - 2; y >= 0; --y) {
        int* row = nearestRows.data() + getIndex(0, y);
        for (std::size_t x = 0; x < across; ++x) {
            const int below = row[x + across];
            const int own = row[x];
            row[x] = std::abs(below - y) < std::abs(own - y) ? below : own;
        }
    }
}

// Every column within the reach of a pixel is a candidate. The columns past both ends hold nothing and the row ends at a whole block, so the inner loop has no branch and runs on several pixels at once.
void CoverageField::findNearest(int row) {
    const std::size_t across = static_cast<std::size_t>(width);
    const std::size_t ahead = static_cast<std::size_t>(reach);
    const std::size_t blocks = (across + kBlock - 1) / kBlock * kBlock;
    rises.assign(blocks + (2 * ahead), farthest + 1);
    for (std::size_t x = 0; x < across; ++x) {
        const int apart = std::min(std::abs(row - nearestRows[getIndex(0, row) + x]), reach + 1);
        rises[x + ahead] = std::min(apart * apart, farthest + 1);
    }

    squares.assign(blocks, farthest + 1);
    nearestColumns.assign(blocks, 0);
    for (int offset = -reach; offset <= reach; ++offset) {
        const int* rise = rises.data() + reach + offset;
        const int away = offset * offset;
        for (std::size_t x = 0; x < blocks; ++x) {
            const int candidate = rise[x] + away;
            const int least = squares[x];
            const int kept = nearestColumns[x];
            nearestColumns[x] = candidate < least ? offset : kept;
            squares[x] = candidate < least ? candidate : least;
        }
    }
}

} // namespace haylen::text
