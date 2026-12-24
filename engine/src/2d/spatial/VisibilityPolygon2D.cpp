#include "haylen/2d/spatial/VisibilityPolygon2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <numbers>
#include <optional>
#include <stdexcept>

#include "haylen/math/Ray2D.hpp"
#include "haylen/math/RayHit2D.hpp"
#include "haylen/math/Raycast2D.hpp"

namespace haylen::spatial2d {

bool VisibilityPolygon2D::isFinite(math::Vec2 point) noexcept {
    return std::isfinite(point.x) && std::isfinite(point.y);
}

bool VisibilityPolygon2D::holds(const math::Segment2D& wall, math::Vec2 point) noexcept {
    const math::Vec2 toStart = wall.start - point;
    const math::Vec2 toEnd = wall.end - point;
    return math::Vec2::cross(toStart, wall.end - wall.start) == 0.0F && math::Vec2::dot(toStart, toEnd) <= 0.0F;
}

const std::vector<math::Vec2>& VisibilityPolygon2D::compute(math::Vec2 origin, std::span<const math::Segment2D> walls, const math::Rect2D& bounds) {
    const bool finite = isFinite(bounds.getMin()) && isFinite(bounds.getMax()) && std::ranges::all_of(walls, [](const math::Segment2D& wall) { return isFinite(wall.start) && isFinite(wall.end); });
    if (!finite) {
        throw std::invalid_argument("A visibility polygon needs finite walls and bounds.");
    }

    if (!(origin.x > bounds.getLeft() && origin.x < bounds.getRight() && origin.y > bounds.getTop() && origin.y < bounds.getBottom())) {
        throw std::invalid_argument("A visibility polygon needs an origin inside its bounds.");
    }

    // The bounds close the view, so every ray from the origin ends on some segment.
    const std::array<math::Vec2, 4> corners{bounds.getMin(), math::Vec2{bounds.getRight(), bounds.getTop()}, bounds.getMax(), math::Vec2{bounds.getLeft(), bounds.getBottom()}};
    segments.clear();
    std::ranges::copy_if(walls, std::back_inserter(segments), [origin](const math::Segment2D& wall) { return !holds(wall, origin); });
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        segments.push_back({corners[corner], corners[(corner + 1) % corners.size()]});
    }

    angles.clear();
    for (const math::Segment2D& segment : segments) {
        for (const math::Vec2 end : {segment.start, segment.end}) {
            const float angle = (end - origin).getAngle();
            angles.insert(angles.end(), {angle - kCornerAngle, angle, angle + kCornerAngle});
        }
    }

    for (float& angle : angles) {
        angle = std::remainder(angle, 2.0F * std::numbers::pi_v<float>);
    }

    std::ranges::sort(angles);
    angles.erase(std::ranges::unique(angles).begin(), angles.end());

    points.clear();
    for (const float angle : angles) {
        const std::optional<math::RayHit2D> hit = math::Raycast2D::segments(math::Ray2D::fromAngle(origin, angle, std::numeric_limits<float>::infinity()), segments);
        if (hit && (points.empty() || math::Vec2::distanceSquared(points.back(), hit->point) > 1e-6F)) {
            points.push_back(hit->point);
        }
    }

    return points;
}

} // namespace haylen::spatial2d
