#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/spatial/Neighbor.hpp"
#include "haylen/spatial/Space.hpp"
#include "haylen/spatial/SpatialHelper.hpp"

namespace haylen::spatial {

// Finds points near other points in a balanced k-d tree, the fastest structure for nearest-neighbor queries over entries that rarely change, such as the probes of a level or the stars of a sky. Entries are points with an optional radius, which queries treat as the balls of the dimension, circles in 2D and spheres in 3D. Changes take effect when `build` runs, and querying a tree changed since its last build throws `std::logic_error`. Queries follow the rules of `HashGrid`, with distances measured to the balls. The dimensions take it as `spatial2d::KdTree2D` and `spatial3d::KdTree3D`, whose ray hits are `Hit`.
template <typename Bounds, typename Hit> class KdTree {
  public:
    using Point = typename Space<Bounds>::Point;
    using Ray = typename Space<Bounds>::Ray;
    using Ball = typename Space<Bounds>::Ball;

    // Adds an entry, or moves an existing one.
    void set(std::uint64_t id, Point point, float radius = 0.0F);

    // Sets every entry of the batch in order, each ball giving the point and the radius of the id at the same position. It checks every entry before it sets any, so a batch with a wrong entry or counts that differ throws `std::invalid_argument` and changes nothing.
    void setAll(std::span<const std::uint64_t> ids, std::span<const Ball> balls);
    bool remove(std::uint64_t id);
    void clear() noexcept;

    // Rebuilds the tree from the current entries in time proportional to n log n.
    void build();
    [[nodiscard]] bool isBuilt() const noexcept {
        return built;
    }

    [[nodiscard]] bool contains(std::uint64_t id) const;
    [[nodiscard]] std::size_t size() const noexcept {
        return entries.size();
    }

    void query(const Bounds& area, std::vector<std::uint64_t>& ids) const;
    void queryPoint(Point point, std::vector<std::uint64_t>& ids) const;
    void raycast(const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const;
    void nearest(Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const;

  protected:
    using Geometry = Space<Bounds>;

    [[nodiscard]] std::optional<Ball> getBall(std::uint64_t id) const;

    // Fills `ids` with the entries whose balls touch the ball.
    void queryBall(const Ball& ball, std::vector<std::uint64_t>& ids) const;

    // Fills `ids` with the entries whose balls the region, such as a frustum, does not classify as outside. A part of the tree whose region lies wholly inside joins without a test.
    template <typename Region> void queryRegion(const Region& region, std::vector<std::uint64_t>& ids) const {
        requireBuilt();
        ids.clear();
        collectInside({.begin = 0, .end = tree.size()}, extent, region, ids);
        std::ranges::sort(ids);
    }

  private:
    struct Entry {
        std::uint64_t id = 0;
        Ball ball{};
    };

    // The part of the tree array a search visits, with the median of the range as its node.
    struct Range {
        std::size_t begin = 0;
        std::size_t end = 0;
        int depth = 0;

        [[nodiscard]] std::size_t getMiddle() const noexcept {
            return begin + (end - begin) / 2;
        }
        [[nodiscard]] Range getLower() const noexcept {
            return {.begin = begin, .end = getMiddle(), .depth = depth + 1};
        }
        [[nodiscard]] Range getUpper() const noexcept {
            return {.begin = getMiddle() + 1, .end = end, .depth = depth + 1};
        }
    };

    [[nodiscard]] static std::size_t axisOf(int depth) noexcept {
        return static_cast<std::size_t>(depth) % Geometry::kAxes;
    }
    [[nodiscard]] static float along(Point point, int depth) noexcept {
        return Geometry::toArray(point)[axisOf(depth)];
    }
    [[nodiscard]] static Point withAlong(Point point, int depth, float value) noexcept {
        auto values = Geometry::toArray(point);
        values[axisOf(depth)] = value;
        return Geometry::toPoint(values);
    }
    static void requireEntry(Point point, float radius);

    void requireBuilt() const;
    void split(Range range);

    // Visits every entry whose ball may touch the box from low to high, pruning the halves the box does not reach. The limits may be infinite.
    template <typename Visit> void visitBox(Range range, Point low, Point high, Visit& visit) const;

    // Keeps the entries of the range that the region does not classify as outside, where `bounds` holds every ball of the range.
    template <typename Region> void collectInside(Range range, const Bounds& bounds, const Region& region, std::vector<std::uint64_t>& ids) const;

    // Returns the bounds of the lower and the upper half of a range, which hold every ball of each half.
    [[nodiscard]] std::pair<Bounds, Bounds> splitBounds(Range range, const Bounds& bounds) const noexcept;

    // Casts against the range that the ray enters at `entry`, and its halves in the order the ray enters their bounds.
    void collectCrossed(Range range, const Bounds& bounds, float entry, const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const;
    void collectNearest(Range range, Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const;

    std::unordered_map<std::uint64_t, Entry> entries;
    std::vector<Entry> tree;
    Bounds extent{};
    float maxRadius = 0.0F;
    bool built = true;
};

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::requireEntry(Point point, float radius) {
    if (!point.isFinite() || !(radius >= 0.0F) || !std::isfinite(radius)) {
        throw std::invalid_argument("A k-d tree entry needs a finite point and a finite radius of zero or more.");
    }
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::set(std::uint64_t id, Point point, float radius) {
    requireEntry(point, radius);
    entries.insert_or_assign(id, Entry{.id = id, .ball = {point, radius}});
    built = false;
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::setAll(std::span<const std::uint64_t> ids, std::span<const Ball> balls) {
    SpatialHelper::requireBatch(ids.size(), balls.size());
    for (const Ball& ball : balls) {
        requireEntry(ball.center, ball.radius);
    }

    for (std::size_t index = 0; index < ids.size(); ++index) {
        set(ids[index], balls[index].center, balls[index].radius);
    }
}

template <typename Bounds, typename Hit> bool KdTree<Bounds, Hit>::remove(std::uint64_t id) {
    if (entries.erase(id) == 0) {
        return false;
    }

    built = false;
    return true;
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::clear() noexcept {
    entries.clear();
    tree.clear();
    extent = {};
    maxRadius = 0.0F;
    built = true;
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::build() {
    tree.clear();
    tree.reserve(entries.size());
    maxRadius = 0.0F;
    for (const auto& [id, entry] : entries) {
        tree.push_back(entry);
        maxRadius = std::max(maxRadius, entry.ball.radius);
        extent = tree.size() == 1 ? entry.ball.getBounds() : Geometry::merge(extent, entry.ball.getBounds());
    }

    // Sorting by id first makes the tree independent of the order the hash map keeps.
    std::ranges::sort(tree, [](const Entry& lhs, const Entry& rhs) { return lhs.id < rhs.id; });
    split({.begin = 0, .end = tree.size(), .depth = 0});
    built = true;
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::split(Range range) {
    if (range.end - range.begin <= 1) {
        return;
    }

    const auto begin = tree.begin() + static_cast<std::ptrdiff_t>(range.begin);
    // clang-format off
    std::nth_element(begin, tree.begin() + static_cast<std::ptrdiff_t>(range.getMiddle()), tree.begin() + static_cast<std::ptrdiff_t>(range.end), [depth = range.depth](const Entry& lhs, const Entry& rhs) {
        const float left = along(lhs.ball.center, depth);
        const float right = along(rhs.ball.center, depth);
        return left != right ? left < right : lhs.id < rhs.id;
    });
    // clang-format on
    split(range.getLower());
    split(range.getUpper());
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::requireBuilt() const {
    if (!built) {
        throw std::logic_error("The k-d tree changed since it was last built, so it needs \"build\" before a query.");
    }
}

template <typename Bounds, typename Hit> bool KdTree<Bounds, Hit>::contains(std::uint64_t id) const {
    return entries.contains(id);
}

template <typename Bounds, typename Hit> std::optional<typename KdTree<Bounds, Hit>::Ball> KdTree<Bounds, Hit>::getBall(std::uint64_t id) const {
    const auto entry = entries.find(id);
    if (entry == entries.end()) {
        return std::nullopt;
    }

    return entry->second.ball;
}

template <typename Bounds, typename Hit> template <typename Visit> void KdTree<Bounds, Hit>::visitBox(Range range, Point low, Point high, Visit& visit) const {
    if (range.begin >= range.end) {
        return;
    }

    const Entry& entry = tree[range.getMiddle()];
    visit(entry);

    // The lower half holds entries up to the plane of the node and the upper half entries from it, and each ball reaches `maxRadius` past its center at most.
    const float plane = along(entry.ball.center, range.depth);
    if (along(low, range.depth) - maxRadius <= plane) {
        visitBox(range.getLower(), low, high, visit);
    }

    if (along(high, range.depth) + maxRadius >= plane) {
        visitBox(range.getUpper(), low, high, visit);
    }
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::query(const Bounds& area, std::vector<std::uint64_t>& ids) const {
    requireBuilt();
    Geometry::requireValid(area);
    ids.clear();
    // clang-format off
    const auto visit = [&](const Entry& entry) {
        if (SpatialHelper::touches(area, entry.ball)) {
            ids.push_back(entry.id);
        }
    };
    // clang-format on
    visitBox({.begin = 0, .end = tree.size()}, Geometry::getLow(area), Geometry::getHigh(area), visit);
    std::ranges::sort(ids);
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::queryBall(const Ball& ball, std::vector<std::uint64_t>& ids) const {
    requireBuilt();
    Geometry::requireBall(ball);
    ids.clear();
    // clang-format off
    const auto visit = [&](const Entry& entry) {
        if (Geometry::overlaps(ball, entry.ball)) {
            ids.push_back(entry.id);
        }
    };
    // clang-format on
    const Bounds box = ball.getBounds();
    visitBox({.begin = 0, .end = tree.size()}, Geometry::getLow(box), Geometry::getHigh(box), visit);
    std::ranges::sort(ids);
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::queryPoint(Point point, std::vector<std::uint64_t>& ids) const {
    SpatialHelper::requirePoint(point);
    queryBall({point, 0.0F}, ids);
}

template <typename Bounds, typename Hit> template <typename Region> void KdTree<Bounds, Hit>::collectInside(Range range, const Bounds& bounds, const Region& region, std::vector<std::uint64_t>& ids) const {
    if (range.begin >= range.end) {
        return;
    }

    // Bounds wholly inside the region hold only balls inside it, which lie next to each other in the array, so they join without a test.
    const auto containment = region.classify(bounds);
    if (containment == Region::Containment::Outside) {
        return;
    }

    if (containment == Region::Containment::Inside) {
        for (std::size_t index = range.begin; index < range.end; ++index) {
            ids.push_back(tree[index].id);
        }

        return;
    }

    const Entry& entry = tree[range.getMiddle()];
    if (region.classify(entry.ball) != Region::Containment::Outside) {
        ids.push_back(entry.id);
    }

    const auto [lower, upper] = splitBounds(range, bounds);
    collectInside(range.getLower(), lower, region, ids);
    collectInside(range.getUpper(), upper, region, ids);
}

// The balls of the lower half reach at most `maxRadius` past the plane of the node, and those of the upper half at most `maxRadius` before it.
template <typename Bounds, typename Hit> std::pair<Bounds, Bounds> KdTree<Bounds, Hit>::splitBounds(Range range, const Bounds& bounds) const noexcept {
    const float plane = along(tree[range.getMiddle()].ball.center, range.depth);
    const Point low = Geometry::getLow(bounds);
    const Point high = Geometry::getHigh(bounds);
    const Point lowerHigh = withAlong(high, range.depth, std::min(along(high, range.depth), plane + maxRadius));
    const Point upperLow = withAlong(low, range.depth, std::max(along(low, range.depth), plane - maxRadius));
    return {Geometry::fromCorners(low, lowerHigh), Geometry::fromCorners(upperLow, high)};
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::collectCrossed(Range range, const Bounds& bounds, float entry, const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const {
    if (range.begin >= range.end || SpatialHelper::isSettled(hits, limit, entry)) {
        return;
    }

    const Entry& node = tree[range.getMiddle()];
    SpatialHelper::addHit<Geometry>(hits, node.id, ray, node.ball);

    const auto [lower, upper] = splitBounds(range, bounds);
    const std::optional<float> lowerEntry = SpatialHelper::enter<Geometry>(ray, lower);
    const std::optional<float> upperEntry = SpatialHelper::enter<Geometry>(ray, upper);
    const bool upperFirst = upperEntry && (!lowerEntry || *upperEntry < *lowerEntry);
    const std::optional<float> soonerEntry = upperFirst ? upperEntry : lowerEntry;
    const std::optional<float> laterEntry = upperFirst ? lowerEntry : upperEntry;
    if (soonerEntry) {
        collectCrossed(upperFirst ? range.getUpper() : range.getLower(), upperFirst ? upper : lower, *soonerEntry, ray, limit, hits);
    }

    if (laterEntry) {
        collectCrossed(upperFirst ? range.getLower() : range.getUpper(), upperFirst ? lower : upper, *laterEntry, ray, limit, hits);
    }
}

// The ray walks the bounds of the halves of the tree in the order it enters them, so a hit near its origin settles the halves beyond it.
template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::raycast(const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const {
    requireBuilt();
    hits.clear();
    const std::optional<float> entry = tree.empty() ? std::nullopt : SpatialHelper::enter<Geometry>(ray, extent);
    if (entry) {
        collectCrossed({.begin = 0, .end = tree.size()}, extent, *entry, ray, limit, hits);
    }

    SpatialHelper::finishHits(hits, limit);
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::collectNearest(Range range, Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const {
    if (range.begin >= range.end) {
        return;
    }

    const Entry& entry = tree[range.getMiddle()];
    const float distance = std::max(0.0F, Point::distance(point, entry.ball.center) - entry.ball.radius);
    if (distance <= maxDistance) {
        SpatialHelper::keepNearest(neighbors, {.id = entry.id, .distance = distance}, count);
    }

    // The half on the side of the point goes first, and the other half only when the split plane is closer than the farthest neighbor kept.
    const float offset = along(point, range.depth) - along(entry.ball.center, range.depth);
    collectNearest(offset <= 0.0F ? range.getLower() : range.getUpper(), point, count, maxDistance, neighbors);
    const float planeDistance = std::fabs(offset) - maxRadius;
    if (!SpatialHelper::isBeyond(neighbors, count, planeDistance, maxDistance)) {
        collectNearest(offset <= 0.0F ? range.getUpper() : range.getLower(), point, count, maxDistance, neighbors);
    }
}

template <typename Bounds, typename Hit> void KdTree<Bounds, Hit>::nearest(Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const {
    requireBuilt();
    SpatialHelper::requirePoint(point);
    SpatialHelper::requireRadius(maxDistance);
    neighbors.clear();
    if (count > 0) {
        collectNearest({.begin = 0, .end = tree.size()}, point, count, maxDistance, neighbors);
    }

    SpatialHelper::finishNearest(neighbors);
}

} // namespace haylen::spatial
