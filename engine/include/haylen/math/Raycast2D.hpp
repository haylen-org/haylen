#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/RayHit2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {

// Casts rays against shapes without a physics world, and composes any cast into bouncing paths and fans. Circles, rectangles and polygons are solid, so a ray that starts inside one hits it at distance zero with a zero normal. Segments and chains are hit from both sides.
class Raycast2D final {
  public:
    // The most reflections of a bouncing ray and the most rays of a fan.
    static constexpr int kMaxBounces = 1024;
    static constexpr std::size_t kMaxFanRays = 65536;
    // How far a bounce moves the next ray off the surface it reflects from, so the next cast never hits that surface again at its origin.
    static constexpr float kSurfaceOffset = 1e-3F;

    // Returns the distances along the ray where it enters and leaves the rectangle, limited to the ray, or nothing when the ray misses the rectangle.
    [[nodiscard]] static std::optional<std::array<float, 2>> clip(const Ray2D& ray, const Rect2D& area) noexcept;

    [[nodiscard]] static std::optional<RayHit2D> segment(const Ray2D& ray, const Segment2D& target) noexcept;
    [[nodiscard]] static std::optional<RayHit2D> rect(const Ray2D& ray, const Rect2D& target) noexcept;
    [[nodiscard]] static std::optional<RayHit2D> circle(const Ray2D& ray, const Circle2D& target) noexcept;

    // The polygon is simple and in either winding. The hit index is the edge that starts at that point index.
    [[nodiscard]] static std::optional<RayHit2D> polygon(const Ray2D& ray, std::span<const Vec2> points) noexcept;

    // Casts against the segments between consecutive points, plus the segment from the last point to the first of a closed chain. The hit index is the first point of the segment.
    [[nodiscard]] static std::optional<RayHit2D> chain(const Ray2D& ray, std::span<const Vec2> points, bool closed) noexcept;

    // Returns the closest hit on any of the segments, whose index is the position of the segment in the list.
    [[nodiscard]] static std::optional<RayHit2D> segments(const Ray2D& ray, std::span<const Segment2D> targets) noexcept;

    // Fills `hits` with every segment the ray crosses, sorted by distance and then by index, keeping at most `limit` hits. A limit of zero keeps them all.
    static void segmentsAll(const Ray2D& ray, std::span<const Segment2D> targets, std::size_t limit, std::vector<RayHit2D>& hits);

    [[nodiscard]] static Vec2 reflect(Vec2 direction, Vec2 normal) noexcept {
        return direction - normal * (2.0F * Vec2::dot(direction, normal));
    }

    // Follows a ray that bounces off every surface it hits, like a laser between mirrors, for at most `bounces` reflections. The function `cast` takes a `Ray2D` and returns an optional hit with `point`, `normal` and `distance` members. The list `hits` receives every bounce point in order, and the returned ray is the last leg of the path, whose end is where the path stops. A hit with a zero normal stops the path.
    template <typename Hit, typename Cast> static Ray2D bounce(Ray2D ray, int bounces, Cast&& cast, std::vector<Hit>& hits) {
        if (bounces < 0 || bounces > kMaxBounces) {
            throw std::invalid_argument("A bouncing ray takes from 0 to " + std::to_string(kMaxBounces) + " bounces.");
        }
        hits.clear();
        for (int reflection = 0;; ++reflection) {
            const std::optional<Hit> hit = cast(ray);
            if (!hit) {
                return ray;
            }

            hits.push_back(*hit);

            if (reflection >= bounces || hit->normal.isZero()) {
                ray.length = hit->distance;
                return ray;
            }

            const Vec2 direction = reflect(ray.direction, hit->normal);
            ray = {hit->point + hit->normal * kSurfaceOffset, direction, ray.length - hit->distance};
        }
    }

    // Casts `count` rays of the given length, spread evenly across an arc of `spread` radians centered on `angle`, like a cone of vision. The list `results` receives one optional hit per ray in order of increasing angle, and a single ray points straight along `angle`.
    template <typename Hit, typename Cast> static void fan(Vec2 origin, float angle, float spread, std::size_t count, float length, Cast&& cast, std::vector<std::optional<Hit>>& results) {
        if (count > kMaxFanRays) {
            throw std::invalid_argument("A fan casts at most " + std::to_string(kMaxFanRays) + " rays.");
        }
        results.clear();
        const float step = count > 1 ? spread / static_cast<float>(count - 1) : 0.0F;
        const float first = count > 1 ? angle - spread * 0.5F : angle;
        for (std::size_t index = 0; index < count; ++index) {
            results.push_back(cast(Ray2D::fromAngle(origin, first + step * static_cast<float>(index), length)));
        }
    }

  private:
    // Returns the unit normal of an edge that faces against the ray direction.
    [[nodiscard]] static Vec2 facingNormal(Vec2 edge, Vec2 direction) noexcept;

    // Returns the distance along the ray where it crosses the segment from `start` to `end`, including both ends.
    [[nodiscard]] static std::optional<float> crossing(const Ray2D& ray, Vec2 start, Vec2 end) noexcept;
};

} // namespace haylen::math
