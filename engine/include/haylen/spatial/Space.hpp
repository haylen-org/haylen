#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <stdexcept>

#include "haylen/math/Box3D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Geometry3D.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit2D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Raycast2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/spatial/SpatialHelper.hpp"

namespace haylen::spatial {

// Describes the geometry of one dimension to the spatial structures, keyed by the bounds of its entries: `math::Rect2D` for 2D and `math::Box3D` for 3D. It names the point, the ball, the ray and the ray hit of the dimension and measures, tests and casts against its bounds, so the structures hold their algorithms once for both dimensions. Bounds that touch count as overlapping, so point-sized entries are found too.
template <typename Bounds> class Space;

template <> class Space<math::Rect2D> final {
  public:
    using Point = math::Vec2;
    using Ball = math::Circle2D;
    using Ray = math::Ray2D;
    using RayHit = math::RayHit2D;

    static constexpr std::size_t kAxes = 2;

    // The farthest cell from the origin that a spatial hash keeps, so every cell and the one past it fit in the 32 bits of a cell coordinate.
    static constexpr float kMaxHashCell = 536870912.0F;

    [[nodiscard]] static std::array<float, kAxes> toArray(Point point) noexcept {
        return {point.x, point.y};
    }
    [[nodiscard]] static Point toPoint(const std::array<float, kAxes>& values) noexcept {
        return {values[0], values[1]};
    }
    [[nodiscard]] static Point getLow(const math::Rect2D& bounds) noexcept {
        return bounds.getMin();
    }
    [[nodiscard]] static Point getHigh(const math::Rect2D& bounds) noexcept {
        return bounds.getMax();
    }
    // Returns the bounds that hold both corners. A rectangle keeps its size, whose sum with the low corner may round to less than the high one, so such a side grows by one step of a float.
    [[nodiscard]] static math::Rect2D fromCorners(Point low, Point high) noexcept {
        math::Rect2D bounds = math::Rect2D::fromMinMax(low, high);
        if (bounds.getRight() < high.x) {
            bounds.width = std::nextafter(bounds.width, std::numeric_limits<float>::infinity());
        }

        if (bounds.getBottom() < high.y) {
            bounds.height = std::nextafter(bounds.height, std::numeric_limits<float>::infinity());
        }

        return bounds;
    }

    // Returns the bounds that hold both bounds to the last bit.
    [[nodiscard]] static math::Rect2D merge(const math::Rect2D& lhs, const math::Rect2D& rhs) noexcept {
        return fromCorners(Point::min(lhs.getMin(), rhs.getMin()), Point::max(lhs.getMax(), rhs.getMax()));
    }

    static void requireValid(const math::Rect2D& bounds) {
        const bool finite = std::isfinite(bounds.x) && std::isfinite(bounds.y) && std::isfinite(bounds.width) && std::isfinite(bounds.height);
        if (!finite || bounds.width < 0.0F || bounds.height < 0.0F) {
            throw std::invalid_argument("Spatial bounds must be finite and have a non-negative size.");
        }
    }

    static void requireBall(const math::Circle2D& circle) {
        SpatialHelper::requirePoint(circle.center);
        if (!(circle.radius >= 0.0F) || !std::isfinite(circle.radius)) {
            throw std::invalid_argument("A spatial circle needs a finite radius of zero or more.");
        }
    }

    // Half the perimeter of the bounds, which grows with the chance that a query meets them.
    [[nodiscard]] static float getCost(const math::Rect2D& bounds) noexcept {
        return bounds.width + bounds.height;
    }

    [[nodiscard]] static bool overlaps(const math::Rect2D& lhs, const math::Rect2D& rhs) noexcept {
        return lhs.getLeft() <= rhs.getRight() && rhs.getLeft() <= lhs.getRight() && lhs.getTop() <= rhs.getBottom() && rhs.getTop() <= lhs.getBottom();
    }

    [[nodiscard]] static bool overlaps(const math::Circle2D& lhs, const math::Circle2D& rhs) noexcept {
        const float reach = lhs.radius + rhs.radius;
        return Point::distanceSquared(lhs.center, rhs.center) <= reach * reach;
    }

    // Returns the distances along the ray where it enters and leaves the bounds within its length, or nothing when it misses them.
    [[nodiscard]] static std::optional<std::array<float, 2>> clip(const Ray& ray, const math::Rect2D& bounds) noexcept {
        return math::Raycast2D::clip(ray, bounds);
    }

    [[nodiscard]] static std::optional<RayHit> raycast(const Ray& ray, const math::Rect2D& bounds) noexcept {
        return math::Raycast2D::rect(ray, bounds);
    }
    [[nodiscard]] static std::optional<RayHit> raycast(const Ray& ray, const math::Circle2D& circle) noexcept {
        return math::Raycast2D::circle(ray, circle);
    }
};

template <> class Space<math::Box3D> final {
  public:
    using Point = math::Vec3;
    using Ball = math::Sphere3D;
    using Ray = math::Ray3D;
    using RayHit = math::RayHit3D;

    static constexpr std::size_t kAxes = 3;

    // The farthest cell from the origin that a spatial hash keeps, so each coordinate of a cell fits in the 21 bits that its key gives an axis.
    static constexpr float kMaxHashCell = 1048575.0F;

    [[nodiscard]] static std::array<float, kAxes> toArray(Point point) noexcept {
        return {point.x, point.y, point.z};
    }
    [[nodiscard]] static Point toPoint(const std::array<float, kAxes>& values) noexcept {
        return {values[0], values[1], values[2]};
    }
    [[nodiscard]] static Point getLow(const math::Box3D& bounds) noexcept {
        return bounds.min;
    }
    [[nodiscard]] static Point getHigh(const math::Box3D& bounds) noexcept {
        return bounds.max;
    }
    [[nodiscard]] static math::Box3D fromCorners(Point low, Point high) noexcept {
        return {low, high};
    }

    // Returns the bounds that hold both bounds to the last bit.
    [[nodiscard]] static math::Box3D merge(const math::Box3D& lhs, const math::Box3D& rhs) noexcept {
        return lhs.merged(rhs);
    }

    static void requireValid(const math::Box3D& bounds) {
        if (!bounds.min.isFinite() || !bounds.max.isFinite() || bounds.isEmpty()) {
            throw std::invalid_argument("Spatial bounds must be finite, and no coordinate of their largest corner may lie below the one of their smallest corner.");
        }
    }

    static void requireBall(const math::Sphere3D& sphere) {
        SpatialHelper::requirePoint(sphere.center);
        if (!(sphere.radius >= 0.0F) || !std::isfinite(sphere.radius)) {
            throw std::invalid_argument("A spatial sphere needs a finite radius of zero or more.");
        }
    }

    // Half the surface area of the bounds, which grows with the chance that a query meets them.
    [[nodiscard]] static float getCost(const math::Box3D& bounds) noexcept {
        const math::Vec3 size = bounds.getSize();
        return size.x * size.y + size.y * size.z + size.z * size.x;
    }

    [[nodiscard]] static bool overlaps(const math::Box3D& lhs, const math::Box3D& rhs) noexcept {
        return lhs.intersects(rhs);
    }

    [[nodiscard]] static bool overlaps(const math::Sphere3D& lhs, const math::Sphere3D& rhs) noexcept {
        return lhs.intersects(rhs);
    }

    // Returns the distances along the ray where it enters and leaves the bounds within its length, or nothing when it misses them.
    [[nodiscard]] static std::optional<std::array<float, 2>> clip(const Ray& ray, const math::Box3D& bounds) noexcept {
        const std::array<float, kAxes> origin = toArray(ray.origin);
        const std::array<float, kAxes> direction = toArray(ray.direction);
        const std::array<float, kAxes> low = toArray(bounds.min);
        const std::array<float, kAxes> high = toArray(bounds.max);
        float enter = 0.0F;
        float leave = ray.length;
        for (std::size_t axis = 0; axis < kAxes; ++axis) {
            if (direction[axis] == 0.0F) {
                if (origin[axis] < low[axis] || origin[axis] > high[axis]) {
                    return std::nullopt;
                }

                continue;
            }

            const float toLow = (low[axis] - origin[axis]) / direction[axis];
            const float toHigh = (high[axis] - origin[axis]) / direction[axis];
            enter = std::max(enter, std::min(toLow, toHigh));
            leave = std::min(leave, std::max(toLow, toHigh));
        }

        if (enter > leave) {
            return std::nullopt;
        }

        return std::array<float, 2>{enter, leave};
    }

    [[nodiscard]] static std::optional<RayHit> raycast(const Ray& ray, const math::Box3D& bounds) noexcept {
        return math::Geometry3D::raycast(ray, bounds);
    }
    [[nodiscard]] static std::optional<RayHit> raycast(const Ray& ray, const math::Sphere3D& sphere) noexcept {
        return math::Geometry3D::raycast(ray, sphere);
    }
};

} // namespace haylen::spatial
