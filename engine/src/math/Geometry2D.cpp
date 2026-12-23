#include "haylen/math/Geometry2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

#include "haylen/math/Math.hpp"
#include "math/Triangulator.hpp"

namespace haylen::math {

bool Geometry2D::intersects(const Circle2D& lhs, const Circle2D& rhs) noexcept {
    const float radius = lhs.radius + rhs.radius;
    return Vec2::distanceSquared(lhs.center, rhs.center) <= radius * radius;
}

bool Geometry2D::intersects(const Circle2D& circle, const Rect2D& rect) noexcept {
    return Vec2::distanceSquared(rect.clamp(circle.center), circle.center) <= circle.radius * circle.radius;
}

std::optional<Vec2> Geometry2D::intersection(const Segment2D& lhs, const Segment2D& rhs) noexcept {
    const Vec2 r = lhs.end - lhs.start;
    const Vec2 s = rhs.end - rhs.start;
    const float denominator = Vec2::cross(r, s);
    if (std::fabs(denominator) <= 1e-9F) {
        return std::nullopt;
    }

    const Vec2 offset = rhs.start - lhs.start;
    const float t = Vec2::cross(offset, s) / denominator;
    const float u = Vec2::cross(offset, r) / denominator;
    if (t < 0.0F || t > 1.0F || u < 0.0F || u > 1.0F) {
        return std::nullopt;
    }

    return lhs.start + r * t;
}

Vec2 Geometry2D::closestPoint(const Segment2D& segment, Vec2 point) noexcept {
    const Vec2 direction = segment.end - segment.start;
    const float lengthSquared = direction.getLengthSquared();
    if (lengthSquared <= 0.0F) {
        return segment.start;
    }

    const float t = std::clamp(Vec2::dot(point - segment.start, direction) / lengthSquared, 0.0F, 1.0F);
    return segment.start + direction * t;
}

float Geometry2D::distanceToSegment(const Segment2D& segment, Vec2 point) noexcept {
    return Vec2::distance(closestPoint(segment, point), point);
}

bool Geometry2D::contains(std::span<const Vec2> polygon, Vec2 point) noexcept {
    bool inside = false;
    for (std::size_t current = 0, previous = polygon.size() - 1; current < polygon.size(); previous = current++) {
        const Vec2 a = polygon[current];
        const Vec2 b = polygon[previous];
        const bool crosses = (a.y > point.y) != (b.y > point.y);
        if (crosses && point.x < (b.x - a.x) * (point.y - a.y) / (b.y - a.y) + a.x) {
            inside = !inside;
        }
    }

    return inside;
}

// Measures from the first point, so a small polygon far from the origin keeps its area.
float Geometry2D::signedArea(std::span<const Vec2> polygon) noexcept {
    float area = 0.0F;
    for (std::size_t index = 2; index < polygon.size(); ++index) {
        area += Vec2::cross(polygon[index - 1] - polygon.front(), polygon[index] - polygon.front());
    }

    return area * 0.5F;
}

Vec2 Geometry2D::centroid(std::span<const Vec2> polygon) noexcept {
    const float area = signedArea(polygon);
    if (std::fabs(area) <= 1e-9F) {
        const Vec2 sum = std::accumulate(polygon.begin(), polygon.end(), Vec2{});
        return polygon.empty() ? Vec2{} : sum / static_cast<float>(polygon.size());
    }

    Vec2 center{};
    for (std::size_t index = 2; index < polygon.size(); ++index) {
        const Vec2 before = polygon[index - 1] - polygon.front();
        const Vec2 point = polygon[index] - polygon.front();
        center += (before + point) * Vec2::cross(before, point);
    }

    return polygon.front() + center / (6.0F * area);
}

bool Geometry2D::isConvex(std::span<const Vec2> polygon) noexcept {
    if (polygon.size() < 3) {
        return false;
    }

    float winding = 0.0F;
    float turning = 0.0F;
    for (std::size_t index = 0; index < polygon.size(); ++index) {
        const Vec2 a = polygon[index];
        const Vec2 b = polygon[(index + 1) % polygon.size()];
        const Vec2 c = polygon[(index + 2) % polygon.size()];
        const float turn = Vec2::cross(b - a, c - b);
        if (turn == 0.0F) {
            continue;
        }

        if (winding != 0.0F && (turn > 0.0F) != (winding > 0.0F)) {
            return false;
        }

        winding = turn;
        turning += Math::atan2(turn, Vec2::dot(b - a, c - b));
    }

    // Turning one way at every vertex adds up to a whole number of turns, and a star such as a pentagram goes around more than once.
    return winding != 0.0F && std::fabs(turning) < Math::kTau * 1.5F;
}

Rect2D Geometry2D::bounds(std::span<const Vec2> points) noexcept {
    if (points.empty()) {
        return {};
    }

    Vec2 minimum = points.front();
    Vec2 maximum = points.front();
    for (const Vec2 point : points) {
        minimum = Vec2::min(minimum, point);
        maximum = Vec2::max(maximum, point);
    }

    return Rect2D::fromMinMax(minimum, maximum);
}

std::vector<Vec2> Geometry2D::convexHull(std::span<const Vec2> points) {
    // Points with a NaN coordinate have no place in the order, so they are left out.
    std::vector<Vec2> sorted(points.begin(), points.end());
    std::erase_if(sorted, [](Vec2 point) { return std::isnan(point.x) || std::isnan(point.y); });
    // clang-format off
    std::sort(sorted.begin(), sorted.end(), [](Vec2 lhs, Vec2 rhs) {
        return lhs.x < rhs.x || (lhs.x == rhs.x && lhs.y < rhs.y);
    });
    // clang-format on
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
    if (sorted.size() < 3) {
        return sorted;
    }

    // Andrew's monotone chain builds the lower hull, then the upper hull.
    std::vector<Vec2> hull(sorted.size() * 2);
    std::size_t count = 0;
    for (const Vec2 point : sorted) {
        while (count >= 2 && Vec2::cross(hull[count - 1] - hull[count - 2], point - hull[count - 2]) <= 0.0F) {
            --count;
        }

        hull[count++] = point;
    }

    const std::size_t lowerCount = count + 1;
    for (std::size_t index = sorted.size() - 1; index > 0; --index) {
        const Vec2 point = sorted[index - 1];
        while (count >= lowerCount && Vec2::cross(hull[count - 1] - hull[count - 2], point - hull[count - 2]) <= 0.0F) {
            --count;
        }

        hull[count++] = point;
    }

    hull.resize(count - 1);
    return hull;
}

std::vector<std::uint32_t> Geometry2D::triangulate(std::span<const Vec2> polygon) {
    Triangulator triangulator;
    const std::array<std::uint32_t, 1> counts{static_cast<std::uint32_t>(polygon.size())};
    triangulator.triangulate(polygon, counts);
    return triangulator.getTriangles();
}

std::vector<std::uint32_t> Geometry2D::triangulate(std::span<const std::vector<Vec2>> shape) {
    std::vector<Vec2> points;
    std::vector<std::uint32_t> counts;
    for (const std::vector<Vec2>& outline : shape) {
        points.insert(points.end(), outline.begin(), outline.end());
        counts.push_back(static_cast<std::uint32_t>(outline.size()));
    }

    Triangulator triangulator;
    triangulator.triangulate(points, counts);
    return triangulator.getTriangles();
}

} // namespace haylen::math
