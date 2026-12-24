#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include "haylen/spatial/GridRay.hpp"
#include "haylen/spatial/Neighbor.hpp"
#include "haylen/spatial/Space.hpp"
#include "haylen/spatial/SpatialHelper.hpp"

namespace haylen::spatial {

// Buckets bounds into a uniform grid of square or cubic cells so queries only visit nearby entries. Callers pick the ids, and bounds that touch count as overlapping, so point-sized entries are found too. It suits many entries of similar size that move every frame, such as particles, crowds or bullets. An entry may cover at most 65536 cells and must lie within `Space::kMaxHashCell` cells of the origin, and `set` throws `std::invalid_argument` otherwise. The dimensions take it as `spatial2d::HashGrid2D` and `spatial3d::HashGrid3D`, whose ray hits are `Hit`.
template <typename Bounds, typename Hit> class HashGrid {
  public:
    using Point = typename Space<Bounds>::Point;
    using Ray = typename Space<Bounds>::Ray;
    using Ball = typename Space<Bounds>::Ball;

    // The cell size is the edge of every cell.
    explicit HashGrid(float gridCellSize);

    // Adds an entry, or moves an existing one to new bounds.
    void set(std::uint64_t id, const Bounds& bounds);

    // Sets every entry of the batch in order, the same as calling `set` for each id with the bounds at the same position. It checks every entry before it sets any, so a batch with a wrong entry or counts that differ throws `std::invalid_argument` and changes nothing.
    void setAll(std::span<const std::uint64_t> ids, std::span<const Bounds> bounds);
    bool remove(std::uint64_t id);
    void clear() noexcept;

    [[nodiscard]] bool contains(std::uint64_t id) const;
    [[nodiscard]] std::optional<Bounds> getBounds(std::uint64_t id) const;
    [[nodiscard]] std::size_t size() const noexcept {
        return entries.size();
    }
    [[nodiscard]] float getCellSize() const noexcept {
        return cellSize;
    }

    // Queries fill `ids` with each matching id once, in ascending order, so results never depend on insertion history.
    void query(const Bounds& area, std::vector<std::uint64_t>& ids) const;
    void queryPoint(Point point, std::vector<std::uint64_t>& ids) const;

    // Fills `hits` with the entries the ray crosses, sorted by distance and then by id, keeping at most `limit` hits unless the limit is zero. The ray only travels across the cells that ever held entries, so its length may be infinite.
    void raycast(const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const;

    // Fills `neighbors` with up to `count` entries whose bounds lie within `maxDistance` of the point, closest first and then by id.
    void nearest(Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const;

  protected:
    using Geometry = Space<Bounds>;

    // Fills `ids` with the entries whose bounds the ball touches.
    void queryBall(const Ball& ball, std::vector<std::uint64_t>& ids) const;

    // Fills `ids` with the entries whose bounds the region, such as a frustum, does not classify as outside, testing each entry once, since a region reaches across far more cells than its entries fill.
    template <typename Region> void queryRegion(const Region& region, std::vector<std::uint64_t>& ids) const {
        ids.clear();
        for (const auto& [id, entry] : entries) {
            if (region.classify(entry.bounds) != Region::Containment::Outside) {
                ids.push_back(id);
            }
        }

        std::ranges::sort(ids);
    }

  private:
    static constexpr std::size_t kAxes = Geometry::kAxes;

    using Cell = std::array<int, kAxes>;
    using Limits = std::array<double, kAxes>;

    struct CellRange {
        Cell low{};
        Cell high = filled(-1);

        [[nodiscard]] bool operator==(const CellRange&) const noexcept = default;

        [[nodiscard]] bool isEmpty() const noexcept {
            for (std::size_t axis = 0; axis < kAxes; ++axis) {
                if (high[axis] < low[axis]) {
                    return true;
                }
            }

            return false;
        }
        [[nodiscard]] bool contains(const Cell& cell) const noexcept {
            for (std::size_t axis = 0; axis < kAxes; ++axis) {
                if (cell[axis] < low[axis] || cell[axis] > high[axis]) {
                    return false;
                }
            }

            return true;
        }
        [[nodiscard]] std::uint64_t getCount() const noexcept {
            std::uint64_t count = 1;
            for (std::size_t axis = 0; axis < kAxes; ++axis) {
                count *= static_cast<std::uint64_t>(std::int64_t{high[axis]} - low[axis] + 1);
            }

            return count;
        }
    };

    struct Entry {
        Bounds bounds;
        CellRange cells;
    };

    // Each coordinate of a cell takes an equal share of the 64 bits of a key, shifted to stay positive.
    static constexpr unsigned kKeyBits = 64U / kAxes;
    static constexpr std::uint64_t kKeyMask = (std::uint64_t{1} << kKeyBits) - 1U;
    static constexpr std::int64_t kCellOffset = std::int64_t{1} << (kKeyBits - 1U);
    static constexpr std::uint64_t kMaxEntryCells = 65536U;

    // How far a point of a ray rounds, as a share of the coordinates and the distance that it comes from.
    static constexpr float kRayRounding = 8.0F * std::numeric_limits<float>::epsilon();

    [[nodiscard]] static constexpr Cell filled(int value) noexcept {
        Cell cell{};
        cell.fill(value);
        return cell;
    }

    [[nodiscard]] static std::uint64_t cellKey(const Cell& cell) noexcept;
    [[nodiscard]] static Cell cellOfKey(std::uint64_t key) noexcept;

    // Calls `visit(cell)` for every cell of the range, the first axis fastest.
    template <typename Visit> static void forEachCell(const CellRange& range, const Visit& visit);

    // Returns the cell of a coordinate as a whole number, which is infinite when the coordinate lies too far for any cell.
    [[nodiscard]] float cellOf(float value) const noexcept {
        return std::floor(value / cellSize);
    }
    [[nodiscard]] Limits cellsOf(Point point) const noexcept;

    // Throws `std::invalid_argument` for bounds that are not valid or cover too many cells or cells too far away.
    void requireCells(const Bounds& bounds) const;
    [[nodiscard]] CellRange entryCellsOf(const Bounds& bounds) const;

    // Returns the cells of an area that lie inside the occupied cells, which is empty when the area misses them.
    [[nodiscard]] CellRange occupiedCellsOf(const Bounds& area) const noexcept;
    [[nodiscard]] Bounds getOccupiedBox() const noexcept;

    // Gathers the ids of the cells into `ids`, each once and in ascending order.
    void collect(const CellRange& cells, std::vector<std::uint64_t>& ids) const;
    void link(std::uint64_t id, const CellRange& cells);
    void unlink(std::uint64_t id, const CellRange& cells);

    // Offers the entries of one bucket to a nearest query around the center cell, each from the cell of the entry closest to the center only, so every entry comes once.
    void offerBucket(const Cell& cell, const Cell& center, Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const;
    void scanNearest(Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const;
    void scanCrossed(const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const;

    // Returns the cells that meet at a point of a ray at the distance from its origin, the cells on both sides of an edge that lies within the rounding of the point.
    [[nodiscard]] CellRange cellsAround(Point point, float distance) const noexcept;

    float cellSize;
    std::unordered_map<std::uint64_t, std::vector<std::uint64_t>> buckets;
    std::unordered_map<std::uint64_t, Entry> entries;

    // The cells that ever held an entry since the last clear, which bounds how far a nearest query or a ray searches.
    CellRange occupied;
};

template <typename Bounds, typename Hit> HashGrid<Bounds, Hit>::HashGrid(float gridCellSize) : cellSize(gridCellSize) {
    if (!(gridCellSize > 0.0F) || !std::isfinite(gridCellSize)) {
        throw std::invalid_argument("A spatial hash needs a positive cell size.");
    }
}

template <typename Bounds, typename Hit> std::uint64_t HashGrid<Bounds, Hit>::cellKey(const Cell& cell) noexcept {
    std::uint64_t key = 0;
    for (const int value : cell) {
        key = (key << kKeyBits) | (static_cast<std::uint64_t>(std::int64_t{value} + kCellOffset) & kKeyMask);
    }

    return key;
}

template <typename Bounds, typename Hit> typename HashGrid<Bounds, Hit>::Cell HashGrid<Bounds, Hit>::cellOfKey(std::uint64_t key) noexcept {
    Cell cell{};
    for (std::size_t axis = kAxes; axis-- > 0;) {
        cell[axis] = static_cast<int>(static_cast<std::int64_t>(key & kKeyMask) - kCellOffset);
        key >>= kKeyBits;
    }

    return cell;
}

template <typename Bounds, typename Hit> template <typename Visit> void HashGrid<Bounds, Hit>::forEachCell(const CellRange& range, const Visit& visit) {
    if (range.isEmpty()) {
        return;
    }

    Cell cell = range.low;
    for (;;) {
        visit(cell);
        std::size_t axis = 0;
        while (axis < kAxes && cell[axis] == range.high[axis]) {
            cell[axis] = range.low[axis];
            ++axis;
        }

        if (axis == kAxes) {
            return;
        }

        ++cell[axis];
    }
}

template <typename Bounds, typename Hit> typename HashGrid<Bounds, Hit>::Limits HashGrid<Bounds, Hit>::cellsOf(Point point) const noexcept {
    const auto values = Geometry::toArray(point);
    Limits cells{};
    for (std::size_t axis = 0; axis < kAxes; ++axis) {
        cells[axis] = cellOf(values[axis]);
    }

    return cells;
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::requireCells(const Bounds& bounds) const {
    Geometry::requireValid(bounds);
    const Limits low = cellsOf(Geometry::getLow(bounds));
    const Limits high = cellsOf(Geometry::getHigh(bounds));
    double covered = 1.0;
    for (std::size_t axis = 0; axis < kAxes; ++axis) {
        if (!(std::fabs(low[axis]) <= Geometry::kMaxHashCell) || !(std::fabs(high[axis]) <= Geometry::kMaxHashCell)) {
            throw std::invalid_argument(std::format("A spatial hash entry must lie within {} cells of the origin.", static_cast<std::int64_t>(Geometry::kMaxHashCell)));
        }

        covered *= high[axis] - low[axis] + 1.0;
    }

    if (covered > static_cast<double>(kMaxEntryCells)) {
        throw std::invalid_argument("A spatial hash entry may cover at most 65536 cells, so the cell size should be closer to the size of the entries.");
    }
}

template <typename Bounds, typename Hit> typename HashGrid<Bounds, Hit>::CellRange HashGrid<Bounds, Hit>::entryCellsOf(const Bounds& bounds) const {
    requireCells(bounds);
    const Limits low = cellsOf(Geometry::getLow(bounds));
    const Limits high = cellsOf(Geometry::getHigh(bounds));
    CellRange cells;
    for (std::size_t axis = 0; axis < kAxes; ++axis) {
        cells.low[axis] = static_cast<int>(low[axis]);
        cells.high[axis] = static_cast<int>(high[axis]);
    }

    return cells;
}

template <typename Bounds, typename Hit> typename HashGrid<Bounds, Hit>::CellRange HashGrid<Bounds, Hit>::occupiedCellsOf(const Bounds& area) const noexcept {
    if (occupied.isEmpty()) {
        return {};
    }

    const Limits low = cellsOf(Geometry::getLow(area));
    const Limits high = cellsOf(Geometry::getHigh(area));
    CellRange cells;
    for (std::size_t axis = 0; axis < kAxes; ++axis) {
        const double first = std::clamp<double>(low[axis], occupied.low[axis], occupied.high[axis] + 1);
        const double last = std::clamp<double>(high[axis], occupied.low[axis] - 1, occupied.high[axis]);
        if (first > last) {
            return {};
        }

        cells.low[axis] = static_cast<int>(first);
        cells.high[axis] = static_cast<int>(last);
    }

    return cells;
}

template <typename Bounds, typename Hit> Bounds HashGrid<Bounds, Hit>::getOccupiedBox() const noexcept {
    std::array<float, kAxes> low{};
    std::array<float, kAxes> high{};
    for (std::size_t axis = 0; axis < kAxes; ++axis) {
        low[axis] = static_cast<float>(occupied.low[axis]) * cellSize;
        high[axis] = static_cast<float>(occupied.high[axis] + 1) * cellSize;
    }

    return Geometry::fromCorners(Geometry::toPoint(low), Geometry::toPoint(high));
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::link(std::uint64_t id, const CellRange& cells) {
    forEachCell(cells, [&](const Cell& cell) { buckets[cellKey(cell)].push_back(id); });
    if (occupied.isEmpty()) {
        occupied = cells;
        return;
    }

    for (std::size_t axis = 0; axis < kAxes; ++axis) {
        occupied.low[axis] = std::min(occupied.low[axis], cells.low[axis]);
        occupied.high[axis] = std::max(occupied.high[axis], cells.high[axis]);
    }
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::unlink(std::uint64_t id, const CellRange& cells) {
    // clang-format off
    forEachCell(cells, [&](const Cell& cell) {
        const auto bucket = buckets.find(cellKey(cell));
        std::vector<std::uint64_t>& ids = bucket->second;
        *std::ranges::find(ids, id) = ids.back();
        ids.pop_back();
        if (ids.empty()) {
            buckets.erase(bucket);
        }
    });
    // clang-format on
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::set(std::uint64_t id, const Bounds& bounds) {
    const CellRange cells = entryCellsOf(bounds);

    const auto existing = entries.find(id);
    if (existing == entries.end()) {
        entries.emplace(id, Entry{.bounds = bounds, .cells = cells});
        link(id, cells);
        return;
    }

    // Small moves usually stay inside the same cells, which only needs the new bounds.
    Entry& entry = existing->second;
    if (entry.cells != cells) {
        unlink(id, entry.cells);
        link(id, cells);
        entry.cells = cells;
    }

    entry.bounds = bounds;
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::setAll(std::span<const std::uint64_t> ids, std::span<const Bounds> bounds) {
    SpatialHelper::requireBatch(ids.size(), bounds.size());
    for (const Bounds& entry : bounds) {
        requireCells(entry);
    }

    for (std::size_t index = 0; index < ids.size(); ++index) {
        set(ids[index], bounds[index]);
    }
}

template <typename Bounds, typename Hit> bool HashGrid<Bounds, Hit>::remove(std::uint64_t id) {
    const auto entry = entries.find(id);
    if (entry == entries.end()) {
        return false;
    }

    unlink(id, entry->second.cells);
    entries.erase(entry);
    return true;
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::clear() noexcept {
    buckets.clear();
    entries.clear();
    occupied = {};
}

template <typename Bounds, typename Hit> bool HashGrid<Bounds, Hit>::contains(std::uint64_t id) const {
    return entries.contains(id);
}

template <typename Bounds, typename Hit> std::optional<Bounds> HashGrid<Bounds, Hit>::getBounds(std::uint64_t id) const {
    const auto entry = entries.find(id);
    if (entry == entries.end()) {
        return std::nullopt;
    }

    return entry->second.bounds;
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::collect(const CellRange& cells, std::vector<std::uint64_t>& ids) const {
    ids.clear();
    if (cells.isEmpty()) {
        return;
    }

    // A range that covers more cells than there are buckets is cheaper to answer by visiting every bucket.
    if (cells.getCount() > buckets.size()) {
        for (const auto& [key, bucket] : buckets) {
            if (cells.contains(cellOfKey(key))) {
                ids.insert(ids.end(), bucket.begin(), bucket.end());
            }
        }
    } else {
        // clang-format off
        forEachCell(cells, [&](const Cell& cell) {
            const auto bucket = buckets.find(cellKey(cell));
            if (bucket != buckets.end()) {
                ids.insert(ids.end(), bucket->second.begin(), bucket->second.end());
            }
        });
        // clang-format on
    }

    std::ranges::sort(ids);
    ids.erase(std::ranges::unique(ids).begin(), ids.end());
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::query(const Bounds& area, std::vector<std::uint64_t>& ids) const {
    Geometry::requireValid(area);
    collect(occupiedCellsOf(area), ids);
    std::erase_if(ids, [&](std::uint64_t id) { return !Geometry::overlaps(entries.at(id).bounds, area); });
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::queryBall(const Ball& ball, std::vector<std::uint64_t>& ids) const {
    Geometry::requireBall(ball);
    collect(occupiedCellsOf(ball.getBounds()), ids);
    std::erase_if(ids, [&](std::uint64_t id) { return !SpatialHelper::touches(entries.at(id).bounds, ball); });
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::queryPoint(Point point, std::vector<std::uint64_t>& ids) const {
    SpatialHelper::requirePoint(point);
    query(Geometry::fromCorners(point, point), ids);
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::scanCrossed(const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const {
    for (const auto& [id, entry] : entries) {
        SpatialHelper::addHit<Geometry>(hits, id, ray, entry.bounds);
    }

    SpatialHelper::finishHits(hits, limit);
}

template <typename Bounds, typename Hit> typename HashGrid<Bounds, Hit>::CellRange HashGrid<Bounds, Hit>::cellsAround(Point point, float distance) const noexcept {
    const auto values = Geometry::toArray(point);
    CellRange cells;
    for (std::size_t axis = 0; axis < kAxes; ++axis) {
        const float rounding = kRayRounding * (std::fabs(values[axis]) + distance);
        cells.low[axis] = static_cast<int>(cellOf(values[axis] - rounding));
        cells.high[axis] = static_cast<int>(cellOf(values[axis] + rounding));
    }

    return cells;
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::raycast(const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const {
    hits.clear();
    const std::optional<std::array<float, 2>> travel = entries.empty() ? std::nullopt : Geometry::clip(ray, getOccupiedBox());
    if (!travel) {
        return;
    }

    // A ray that crosses more cells than there are entries costs less when it tests every entry.
    const Ray inside{ray.at((*travel)[0]), ray.direction, (*travel)[1] - (*travel)[0]};
    const Limits start = cellsOf(inside.origin);
    const Limits end = cellsOf(inside.getEndPoint());
    double crossed = 1.0;
    for (std::size_t axis = 0; axis < kAxes; ++axis) {
        crossed += std::fabs(end[axis] - start[axis]);
    }

    if (crossed > static_cast<double>(entries.size())) {
        scanCrossed(ray, limit, hits);
        return;
    }

    // clang-format off
    const auto offer = [&](const Cell& cell) {
        const auto bucket = buckets.find(cellKey(cell));
        if (bucket == buckets.end()) {
            return;
        }

        for (const std::uint64_t id : bucket->second) {
            if (!SpatialHelper::hasHit(hits, id)) {
                SpatialHelper::addHit<Geometry>(hits, id, ray, entries.at(id).bounds);
            }
        }
    };
    // clang-format on

    // Cells are visited in the order the ray crosses them, so once the ray enters a cell beyond the last kept hit, no later entry can come closer. A ray through a corner of cells passes only some of the cells that meet there, while an entry that touches the corner may lie in the others alone, so every one of them counts, as at both ends of the ray.
    std::array<float, kAxes> sizes{};
    sizes.fill(cellSize);
    // clang-format off
    GridRay<Bounds>::traverse(inside, Geometry::toPoint(sizes), [&](const Cell& cell, float distance, Point) {
        if (SpatialHelper::isSettled(hits, limit, (*travel)[0] + distance)) {
            return false;
        }

        offer(cell);
        const CellRange around = cellsAround(inside.at(distance), distance);
        if (around.getCount() > 2) {
            forEachCell(around, offer);
        }

        return true;
    });
    // clang-format on
    forEachCell(cellsAround(inside.origin, 0.0F), offer);
    forEachCell(cellsAround(inside.getEndPoint(), inside.length), offer);
    SpatialHelper::finishHits(hits, limit);
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::offerBucket(const Cell& cell, const Cell& center, Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const {
    if (!occupied.contains(cell)) {
        return;
    }

    const auto bucket = buckets.find(cellKey(cell));
    if (bucket == buckets.end()) {
        return;
    }

    for (const std::uint64_t id : bucket->second) {
        const Entry& entry = entries.at(id);
        Cell closest{};
        for (std::size_t axis = 0; axis < kAxes; ++axis) {
            closest[axis] = std::clamp(center[axis], entry.cells.low[axis], entry.cells.high[axis]);
        }

        if (cell != closest) {
            continue;
        }

        const float distance = std::sqrt(SpatialHelper::distanceSquared(entry.bounds, point));
        if (distance <= maxDistance) {
            SpatialHelper::keepNearest(neighbors, {.id = id, .distance = distance}, count);
        }
    }
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::scanNearest(Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const {
    neighbors.clear();
    for (const auto& [id, entry] : entries) {
        const float distance = std::sqrt(SpatialHelper::distanceSquared(entry.bounds, point));
        if (distance <= maxDistance) {
            SpatialHelper::keepNearest(neighbors, {.id = id, .distance = distance}, count);
        }
    }

    SpatialHelper::finishNearest(neighbors);
}

template <typename Bounds, typename Hit> void HashGrid<Bounds, Hit>::nearest(Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const {
    SpatialHelper::requirePoint(point);
    SpatialHelper::requireRadius(maxDistance);
    neighbors.clear();
    if (count == 0 || entries.empty()) {
        return;
    }

    // Shells of cells grow around the cell of the point. An entry first met in shell `r` misses the inner shells, so it lies at least `r - 1` cells away.
    const Limits pointCell = cellsOf(point);
    double gap = 0.0;
    for (std::size_t axis = 0; axis < kAxes; ++axis) {
        gap = std::max({gap, occupied.low[axis] - pointCell[axis], pointCell[axis] - occupied.high[axis]});
    }

    if ((gap - 1.0) * cellSize > maxDistance) {
        return;
    }

    // A point beyond the occupied cells searches from the cell next to them, which only lowers the bounds of the shells.
    Cell center{};
    int firstShell = 0;
    int lastShell = 0;
    for (std::size_t axis = 0; axis < kAxes; ++axis) {
        const int low = occupied.low[axis];
        const int high = occupied.high[axis];
        center[axis] = static_cast<int>(std::clamp(pointCell[axis], low - 1.0, high + 1.0));
        firstShell = std::max({firstShell, low - center[axis], center[axis] - high});
        lastShell = std::max({lastShell, std::abs(center[axis] - low), std::abs(center[axis] - high)});
    }

    std::size_t visited = 0;
    for (int shell = firstShell; shell <= lastShell; ++shell) {
        const float nearestPossible = static_cast<float>(shell - 1) * cellSize;
        if (nearestPossible > maxDistance || (neighbors.size() == count && neighbors.front().distance < nearestPossible)) {
            break;
        }

        // Shells that visit more cells than there are entries cost more than measuring every entry.
        const auto side = static_cast<std::size_t>(2 * shell + 1);
        std::size_t outer = 1;
        std::size_t inner = 1;
        for (std::size_t axis = 0; axis < kAxes; ++axis) {
            outer *= side;
            inner *= side - 2;
        }

        visited += shell == 0 ? 1 : outer - inner;
        if (visited > entries.size()) {
            scanNearest(point, count, maxDistance, neighbors);
            return;
        }

        if (shell == 0) {
            offerBucket(center, center, point, count, maxDistance, neighbors);
            continue;
        }

        // The two faces across the last axis hold every cell of their side of the shell, and the faces across each earlier axis skip the cells of the faces across the later ones.
        for (std::size_t face = kAxes; face-- > 0;) {
            CellRange cells;
            for (std::size_t axis = 0; axis < kAxes; ++axis) {
                const int skipped = axis > face ? 1 : 0;
                cells.low[axis] = std::max(center[axis] - shell + skipped, occupied.low[axis]);
                cells.high[axis] = std::min(center[axis] + shell - skipped, occupied.high[axis]);
            }

            for (const int offset : {-shell, shell}) {
                cells.low[face] = center[face] + offset;
                cells.high[face] = center[face] + offset;
                forEachCell(cells, [&](const Cell& cell) { offerBucket(cell, center, point, count, maxDistance, neighbors); });
            }
        }
    }

    SpatialHelper::finishNearest(neighbors);
}

} // namespace haylen::spatial
