#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/graphics/Image.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

// The convex outline of an area of an image that holds every pixel of the area that is not fully transparent, with room around them for the filter, as a polygon of a few corners. A sprite of the area draws the polygon instead of its whole rectangle, so the transparent corners of a large sprite cost the GPU no fill. A smaller mipmap spreads a pixel further, so the outline keeps a polygon for each level, with more room than the one before. The corners are shares of the area from 0 to 1, in order around the polygon.
class ImageOutline final {
  public:
    static constexpr std::size_t kMinCorners = 3;
    static constexpr std::size_t kMaxCorners = 8;

    // The largest share of its area that an outline covers, past which the rectangle fills about as much and batches with more sprites.
    static constexpr float kMaxCoverage = 0.85F;

    // Traces the area of the image into an outline of at most `maxCorners` corners, or nothing for an area without a visible pixel and for an area whose outline would cover more than `kMaxCoverage` of it. Throws `std::invalid_argument` for an area outside the image and for a count of corners outside `kMinCorners` to `kMaxCorners`.
    [[nodiscard]] static std::optional<ImageOutline> trace(const Image& image, const Image::Area& area, std::size_t maxCorners);

    // The corners for lookups that read no mipmap past the level, where level 0 is the image itself, or none when the polygon of that level would cover more than `kMaxCoverage` of the area, which then draws as its rectangle.
    [[nodiscard]] std::span<const math::Vec2> getCorners(std::size_t level = 0) const noexcept {
        return level < levels.size() ? std::span<const math::Vec2>(levels[level]) : std::span<const math::Vec2>{};
    }

    // The mipmap levels that the outline has corners for, at least 1.
    [[nodiscard]] std::size_t getLevelCount() const noexcept {
        return levels.size();
    }

    // The share of the area that the outline of level 0 covers.
    [[nodiscard]] float getCoverage() const noexcept {
        return coverage;
    }

  private:
    // The first and the last visible pixel of a row of the area.
    struct Row {
        int row = 0;
        int left = 0;
        int right = 0;
    };

    ImageOutline() = default;

    [[nodiscard]] static std::vector<Row> findRows(const Image& image, const Image::Area& area);

    // The corners of the cells of the visible pixels of each row, grown by the margin in texels and kept inside the area.
    [[nodiscard]] static std::vector<math::Vec2> collectPoints(std::span<const Row> rows, math::Vec2 size, float margin);
    [[nodiscard]] static std::vector<math::Vec2> findHull(std::vector<math::Vec2> points);

    // Removes the edge whose neighbours meet with the least area added outside it, until the hull has `maxCorners` corners, or returns false when no edge can go without leaving the area.
    [[nodiscard]] static bool reduce(std::vector<math::Vec2>& hull, std::size_t maxCorners, math::Vec2 size);
    [[nodiscard]] static float getArea(std::span<const math::Vec2> polygon) noexcept;
    [[nodiscard]] static float cross(math::Vec2 lhs, math::Vec2 rhs) noexcept;

    std::vector<std::vector<math::Vec2>> levels;
    float coverage = 0.0F;
};

} // namespace haylen::graphics
