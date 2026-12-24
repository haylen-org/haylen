#include "haylen/graphics/ImageOutline.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

namespace haylen::graphics {

std::optional<ImageOutline> ImageOutline::trace(const Image& image, const Image::Area& area, std::size_t maxCorners) {
    if (area.x < 0 || area.y < 0 || area.width < 1 || area.height < 1 || area.x + area.width > image.getWidth() || area.y + area.height > image.getHeight()) {
        throw std::invalid_argument("The area of an outline needs a size and must lie inside its image.");
    }
    if (maxCorners < kMinCorners || maxCorners > kMaxCorners) {
        throw std::invalid_argument(std::format("An outline has from {} to {} corners, while it was given {}.", kMinCorners, kMaxCorners, maxCorners));
    }

    const std::vector<Row> rows = findRows(image, area);
    if (rows.empty()) {
        return std::nullopt;
    }

    // A lookup of a level reaches less than two of its texels past a pixel that it holds. The margin of each level is about twice the one before, so the polygons soon cover the whole area and the levels end.
    const math::Vec2 size{static_cast<float>(area.width), static_cast<float>(area.height)};
    ImageOutline outline;
    for (float texel = 1.0F;; texel *= 2.0F) {
        std::vector<math::Vec2> hull = findHull(collectPoints(rows, size, texel * 2.0F - 1.0F));
        if (!reduce(hull, maxCorners, size)) {
            break;
        }

        const float share = getArea(hull) / (size.x * size.y);
        if (share > kMaxCoverage) {
            break;
        }

        for (math::Vec2& corner : hull) {
            corner = corner / size;
        }

        if (outline.levels.empty()) {
            outline.coverage = share;
        }

        outline.levels.push_back(std::move(hull));
    }

    if (outline.levels.empty()) {
        return std::nullopt;
    }

    return outline;
}

std::vector<ImageOutline::Row> ImageOutline::findRows(const Image& image, const Image::Area& area) {
    const std::span<const std::uint8_t> pixels = image.getPixels();
    std::vector<Row> rows;
    for (int row = 0; row < area.height; ++row) {
        int left = area.width;
        int right = -1;
        for (int column = 0; column < area.width; ++column) {
            const std::size_t alpha = static_cast<std::size_t>((area.y + row) * image.getWidth() + area.x + column) * 4U + 3U;
            if (pixels[alpha] > 0) {
                left = std::min(left, column);
                right = column;
            }
        }

        if (left <= right) {
            rows.push_back({.row = row, .left = left, .right = right});
        }
    }

    return rows;
}

std::vector<math::Vec2> ImageOutline::collectPoints(std::span<const Row> rows, math::Vec2 size, float margin) {
    std::vector<math::Vec2> points;
    points.reserve(rows.size() * 4);
    for (const Row& row : rows) {
        const float x0 = std::max(0.0F, static_cast<float>(row.left) - margin);
        const float x1 = std::min(size.x, static_cast<float>(row.right + 1) + margin);
        const float y0 = std::max(0.0F, static_cast<float>(row.row) - margin);
        const float y1 = std::min(size.y, static_cast<float>(row.row + 1) + margin);
        points.insert(points.end(), {{x0, y0}, {x1, y0}, {x0, y1}, {x1, y1}});
    }

    return points;
}

// The monotone chain keeps the corners in counter-clockwise order of a y that grows upward and drops the points that lie on an edge.
std::vector<math::Vec2> ImageOutline::findHull(std::vector<math::Vec2> points) {
    std::ranges::sort(points, [](math::Vec2 lhs, math::Vec2 rhs) { return lhs.x != rhs.x ? lhs.x < rhs.x : lhs.y < rhs.y; });
    const auto [last, end] = std::ranges::unique(points);
    points.erase(last, end);
    if (points.size() < 3) {
        return points;
    }

    std::vector<math::Vec2> hull(points.size() * 2);
    std::size_t count = 0;
    for (const math::Vec2 point : points) {
        while (count >= 2 && cross(hull[count - 1] - hull[count - 2], point - hull[count - 2]) <= 0.0F) {
            --count;
        }

        hull[count++] = point;
    }

    const std::size_t lower = count + 1;
    for (auto point = points.rbegin() + 1; point != points.rend(); ++point) {
        while (count >= lower && cross(hull[count - 1] - hull[count - 2], *point - hull[count - 2]) <= 0.0F) {
            --count;
        }

        hull[count++] = *point;
    }

    hull.resize(count - 1);
    return hull;
}

// The edge from `b` to `c` goes when the lines from `a` through `b` and from `d` through `c` meet beyond both inside the area, and its new corner is where they meet.
bool ImageOutline::reduce(std::vector<math::Vec2>& hull, std::size_t maxCorners, math::Vec2 size) {
    while (hull.size() > maxCorners) {
        const std::size_t count = hull.size();
        std::size_t bestEdge = count;
        math::Vec2 bestCorner{};
        float bestArea = std::numeric_limits<float>::infinity();
        for (std::size_t edge = 0; edge < count; ++edge) {
            const math::Vec2 a = hull[(edge + count - 1) % count];
            const math::Vec2 b = hull[edge];
            const math::Vec2 c = hull[(edge + 1) % count];
            const math::Vec2 d = hull[(edge + 2) % count];
            const math::Vec2 alongA = b - a;
            const math::Vec2 alongD = c - d;
            const float denominator = cross(alongA, alongD);
            if (std::fabs(denominator) < 1e-6F) {
                continue;
            }

            const float t = cross(d - a, alongD) / denominator;
            const float s = cross(d - a, alongA) / denominator;
            const math::Vec2 corner = a + alongA * t;
            const bool beyond = t >= 1.0F && s >= 1.0F;
            const bool inside = corner.x >= -1e-3F && corner.y >= -1e-3F && corner.x <= size.x + 1e-3F && corner.y <= size.y + 1e-3F;
            const float added = std::fabs(cross(c - b, corner - b)) * 0.5F;
            if (beyond && inside && added < bestArea) {
                bestEdge = edge;
                bestCorner = math::Vec2{std::clamp(corner.x, 0.0F, size.x), std::clamp(corner.y, 0.0F, size.y)};
                bestArea = added;
            }
        }

        if (bestEdge == count) {
            return false;
        }

        hull[bestEdge] = bestCorner;
        hull.erase(hull.begin() + static_cast<std::ptrdiff_t>((bestEdge + 1) % count));
    }

    return true;
}

float ImageOutline::getArea(std::span<const math::Vec2> polygon) noexcept {
    float doubled = 0.0F;
    for (std::size_t index = 0; index < polygon.size(); ++index) {
        doubled += cross(polygon[index], polygon[(index + 1) % polygon.size()]);
    }

    return std::fabs(doubled) * 0.5F;
}

float ImageOutline::cross(math::Vec2 lhs, math::Vec2 rhs) noexcept {
    return lhs.x * rhs.y - lhs.y * rhs.x;
}

} // namespace haylen::graphics
