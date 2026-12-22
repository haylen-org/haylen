#include "ui/SurfaceProjection.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::ui {

// The map from the unit square onto a quadrilateral solves for the two terms of perspective from the corners, which are zero for a parallelogram. The quadrilateral is convex when the denominator stays above zero at every corner of the square, and so inside it.
std::optional<SurfaceProjection> SurfaceProjection::make(math::Vec2 size, const std::array<math::Vec2, 4>& corners) noexcept {
    if (!(size.x > 0.0F) || !(size.y > 0.0F)) {
        return std::nullopt;
    }

    const auto [topLeft, topRight, bottomRight, bottomLeft] = corners;
    const math::Vec2 across = topRight - bottomRight;
    const math::Vec2 down = bottomLeft - bottomRight;
    const math::Vec2 bend = topLeft - topRight + bottomRight - bottomLeft;

    SurfaceProjection projection;
    projection.size = size;
    const float determinant = across.x * down.y - down.x * across.y;
    if (bend.x != 0.0F || bend.y != 0.0F) {
        if (std::abs(determinant) <= 1e-12F) {
            return std::nullopt;
        }

        projection.g = (bend.x * down.y - down.x * bend.y) / determinant;
        projection.h = (across.x * bend.y - bend.x * across.y) / determinant;
    }

    projection.a = topRight.x - topLeft.x + projection.g * topRight.x;
    projection.b = bottomLeft.x - topLeft.x + projection.h * bottomLeft.x;
    projection.c = topLeft.x;
    projection.d = topRight.y - topLeft.y + projection.g * topRight.y;
    projection.e = bottomLeft.y - topLeft.y + projection.h * bottomLeft.y;
    projection.f = topLeft.y;

    const bool convex = projection.g + 1.0F > 0.0F && projection.h + 1.0F > 0.0F && projection.g + projection.h + 1.0F > 0.0F;
    const float area = (projection.a * projection.e - projection.b * projection.d);
    if (!convex || area == 0.0F || !std::isfinite(area)) {
        return std::nullopt;
    }

    return projection;
}

math::Vec2 SurfaceProjection::map(math::Vec2 point) const noexcept {
    const float u = point.x / size.x;
    const float v = point.y / size.y;
    const float w = g * u + h * v + 1.0F;
    return {(a * u + b * v + c) / w, (d * u + e * v + f) / w};
}

math::Rect2D SurfaceProjection::map(const math::Rect2D& box) const noexcept {
    const std::array<math::Vec2, 4> corners{map(box.getMin()), map(math::Vec2{box.getRight(), box.y}), map(box.getMax()), map(math::Vec2{box.x, box.getBottom()})};
    math::Vec2 min = corners[0];
    math::Vec2 max = corners[0];
    for (const math::Vec2 corner : corners) {
        min = {std::min(min.x, corner.x), std::min(min.y, corner.y)};
        max = {std::max(max.x, corner.x), std::max(max.y, corner.y)};
    }

    return math::Rect2D::fromMinMax(min, max);
}

} // namespace haylen::ui
