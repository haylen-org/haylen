#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/spatial/Neighbor.hpp"

namespace haylen::spatial {

// The rules every spatial structure of both dimensions shares for its queries and their results. A hit is a type with the `id` of its entry and the `hit` of the ray of its dimension, whose `distance` orders the hits.
class SpatialHelper final {
  public:
    template <typename Point> static void requirePoint(Point point) {
        if (!point.isFinite()) {
            throw std::invalid_argument("A spatial query point must be finite.");
        }
    }

    static void requireRadius(float radius) {
        if (!(radius >= 0.0F)) {
            throw std::invalid_argument("A spatial query radius must not be negative.");
        }
    }

    // Throws `std::invalid_argument` when a batch gives a different number of ids and bounds.
    static void requireBatch(std::size_t ids, std::size_t bounds) {
        if (ids != bounds) {
            throw std::invalid_argument("A batch of spatial entries needs as many bounds as ids.");
        }
    }

    template <typename Bounds, typename Point> [[nodiscard]] static float distanceSquared(const Bounds& bounds, Point point) noexcept {
        return Point::distanceSquared(bounds.clamp(point), point);
    }

    // Tells whether the bounds and the ball, a circle or a sphere, touch.
    template <typename Bounds, typename Ball> [[nodiscard]] static bool touches(const Bounds& bounds, const Ball& ball) noexcept {
        return distanceSquared(bounds, ball.center) <= ball.radius * ball.radius;
    }

    // Returns the distance at which the ray enters the bounds in the space `Geometry`, zero when it starts inside, or nothing when it misses them before it ends.
    template <typename Geometry, typename Ray, typename Bounds> [[nodiscard]] static std::optional<float> enter(const Ray& ray, const Bounds& bounds) noexcept {
        const auto travel = Geometry::clip(ray, bounds);
        if (!travel) {
            return std::nullopt;
        }

        return (*travel)[0];
    }

    // Adds the hit of the ray on the shape of an entry to `hits` in the space `Geometry`, when it hits the shape.
    template <typename Geometry, typename Hit, typename Ray, typename Shape> static void addHit(std::vector<Hit>& hits, std::uint64_t id, const Ray& ray, const Shape& shape) {
        if (const auto hit = Geometry::raycast(ray, shape)) {
            insertHit(hits, Hit{.id = id, .hit = *hit});
        }
    }

    // Adds a candidate to `neighbors`, which never holds more than `count` entries and keeps them as a heap with the farthest one first until `finishNearest` sorts them.
    static void keepNearest(std::vector<Neighbor>& neighbors, const Neighbor& candidate, std::size_t count) {
        if (count == 0 || (neighbors.size() == count && !(candidate < neighbors.front()))) {
            return;
        }

        if (neighbors.size() == count) {
            std::pop_heap(neighbors.begin(), neighbors.end());
            neighbors.pop_back();
        }

        neighbors.push_back(candidate);
        std::push_heap(neighbors.begin(), neighbors.end());
    }

    // Tells whether a search that keeps `count` neighbors can skip what lies at `distance` or farther.
    [[nodiscard]] static bool isBeyond(const std::vector<Neighbor>& neighbors, std::size_t count, float distance, float maxDistance) noexcept {
        return distance > maxDistance || (neighbors.size() == count && distance > neighbors.front().distance);
    }

    // Sorts the neighbors that `keepNearest` kept by distance and then by id.
    static void finishNearest(std::vector<Neighbor>& neighbors) {
        std::sort_heap(neighbors.begin(), neighbors.end());
    }

    // Adds a hit to `hits`, which stays sorted by distance and then by id.
    template <typename Hit> static void insertHit(std::vector<Hit>& hits, const Hit& hit) {
        const auto closer = [](const Hit& lhs, const Hit& rhs) { return lhs.hit.distance != rhs.hit.distance ? lhs.hit.distance < rhs.hit.distance : lhs.id < rhs.id; };
        hits.insert(std::ranges::upper_bound(hits, hit, closer), hit);
    }

    // Tells whether `hits` already holds `limit` hits that all come before the distance, so nothing farther can make the cut, while a hit at the same distance still can by its id.
    template <typename Hit> [[nodiscard]] static bool isSettled(const std::vector<Hit>& hits, std::size_t limit, float distance) noexcept {
        return limit > 0 && hits.size() >= limit && hits[limit - 1].hit.distance < distance;
    }

    template <typename Hit> [[nodiscard]] static bool hasHit(const std::vector<Hit>& hits, std::uint64_t id) noexcept {
        return std::ranges::any_of(hits, [id](const Hit& hit) { return hit.id == id; });
    }

    // Keeps at most `limit` of the sorted hits unless the limit is zero.
    template <typename Hit> static void finishHits(std::vector<Hit>& hits, std::size_t limit) {
        if (limit > 0 && hits.size() > limit) {
            hits.resize(limit);
        }
    }
};

} // namespace haylen::spatial
