#pragma once

#include <cstddef>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include <core/Scanline.h>
#include <core/Shape.h>

namespace haylen::text {

// Measures how far each pixel of a glyph lies from its outline, up to a spread in pixels past which every distance counts the same. A pixel measures only the edges that can lie nearest to it, which it finds by tiles of pixels, and takes the distance that measuring every edge gives.
class OutlineDistances {
  public:
    // Reads the edges of a normalized shape, which stays alive while the distances measure.
    OutlineDistances(const msdfgen::Shape& outline, int spreadPixels);

    // Returns how far a point lies from the edge of the outline, below zero outside it and in its holes.
    [[nodiscard]] double measure(const msdfgen::Point2& point);

    // Writes the distances of a field in rows from the top as shares of the range, with the edge at 0.5, the inside above it and the spread at 0 and 1. The first pixel starts at the offset.
    void write(std::span<float> samples, int width, int height, int offsetX, int offsetY);

  private:
    // How many pixels a side of a tile has.
    static constexpr int kTile = 8;
    // How far beyond its box an edge may measure through rounding, in pixels.
    static constexpr double kSlack = 1e-6;
    // The most edges whose crossings are looked for, pair by pair. A larger outline measures as if its contours crossed, which takes longer for the same distances.
    static constexpr std::size_t kComparedEdges = 1024;
    static constexpr std::size_t kNone = std::numeric_limits<std::size_t>::max();

    struct Edge {
        const msdfgen::EdgeSegment* segment = nullptr;
        msdfgen::Shape::Bounds box{};
    };

    // One contour of the shape, or all of them as one where none overlaps. The edges from `first` to `last` belong to it, and those near the tile are the candidates from `firstNear` to `lastNear`.
    struct Contour {
        std::size_t first = 0;
        std::size_t last = 0;
        std::size_t firstNear = 0;
        std::size_t lastNear = 0;
        // The edge that lay nearest to the last pixel, which most often is the nearest one again.
        std::size_t nearest = kNone;
        int winding = 1;
        // The distance of the pixel, positive on the side that the contour fills.
        msdfgen::SignedDistance distance{};
        // Whether the contour may cross itself, so the side of its nearest edge may turn over far from every edge.
        bool crossing = false;
        // Whether the contour lies past the spread everywhere in the tile, so the distance of the middle of the tile stands for every pixel.
        bool distant = false;
    };

    // Finds the edges near a tile and returns whether any pixel of the tile lies within the spread of an edge.
    [[nodiscard]] bool enterTile(const msdfgen::Point2& middle, double reach);
    void measure(Contour& contour, const msdfgen::Point2& point, std::span<const std::size_t> near);
    [[nodiscard]] double combine() const;
    // Turns over the pixels whose side of the edge disagrees with the fill of the whole outline, since the nearest edge of a pixel where contours meet may lie on either side.
    void correctSides(std::span<float> samples, int width, int height, int offsetX, int offsetY) const;
    [[nodiscard]] std::span<const std::size_t> getOwn(const Contour& contour) const;
    // Returns whether contours that wind the same way may share a part of their inside, which only measuring each one by itself keeps whole.
    [[nodiscard]] bool mayOverlap();
    [[nodiscard]] bool holds(Contour& contour, const Contour& other);
    [[nodiscard]] bool mayCross(const Contour& contour, const Contour& other) const;
    [[nodiscard]] bool mayCrossItself(const Contour& contour) const;
    [[nodiscard]] static bool mayCross(const Edge& first, const Edge& second);
    // Returns whether the second edge lies on one side of the first one, measured across the line through its ends.
    [[nodiscard]] static bool isApart(const msdfgen::EdgeSegment& first, const msdfgen::EdgeSegment& second);
    [[nodiscard]] static double getSquaredDistance(const msdfgen::Shape::Bounds& box, const msdfgen::Point2& point) noexcept;

    std::vector<Edge> edges{};
    std::vector<Contour> contours{};
    std::vector<std::size_t> every{};
    std::vector<std::size_t> candidates{};
    bool overlaps = false;
    double spread = 0.0;
};

} // namespace haylen::text
