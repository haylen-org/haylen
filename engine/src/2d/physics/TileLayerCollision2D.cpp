#include "2d/physics/TileLayerCollision2D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>
#include <variant>

#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Geometry2D.hpp"

namespace haylen::physics2d {

TileLayerCollision2D::TileLayerCollision2D(Body2D owner, std::uint32_t layerId, math::Vec2 corner, math::Vec2 size) : body(owner), layer(layerId), origin(corner), cellSize(size) {}

std::int64_t TileLayerCollision2D::key(int column, int row) noexcept {
    return static_cast<std::int64_t>(static_cast<std::uint64_t>(static_cast<std::uint32_t>(row)) << 32U | static_cast<std::uint32_t>(column));
}

int TileLayerCollision2D::columnOf(std::int64_t cell) noexcept {
    return static_cast<int>(static_cast<std::uint32_t>(static_cast<std::uint64_t>(cell)));
}

int TileLayerCollision2D::rowOf(std::int64_t cell) noexcept {
    return static_cast<int>(static_cast<std::uint32_t>(static_cast<std::uint64_t>(cell) >> 32U));
}

bool TileLayerCollision2D::isSolid(const Cell& cell) noexcept {
    return cell.full || !cell.outlines.empty();
}

bool TileLayerCollision2D::isFull(int column, int row) const noexcept {
    const auto found = cells.find(key(column, row));
    return found != cells.end() && found->second.cell.full;
}

math::Rect2D TileLayerCollision2D::cellBounds(int column, int row) const noexcept {
    return {origin.x + static_cast<float>(column) * cellSize.x, origin.y + static_cast<float>(row) * cellSize.y, cellSize.x, cellSize.y};
}

int TileLayerCollision2D::getReach() const noexcept {
    return 1 + extent * 2;
}

void TileLayerCollision2D::setCell(int column, int row, Cell value) {
    const std::int64_t cell = key(column, row);
    if (const auto found = cells.find(cell); found != cells.end()) {
        detach(found->second.children);
        cells.erase(found);
    }

    changed.push_back(cell);

    if (!isSolid(value) && value.parts.empty()) {
        return;
    }

    // Every outline winds the same way, so overlapping shapes add up instead of cutting holes into each other.
    for (math::Polygon2D::Outline& outline : value.outlines) {
        if (math::Geometry2D::signedArea(outline) < 0.0F) {
            std::reverse(outline.begin(), outline.end());
        }
    }

    // Shapes that stand out of their cell widen the neighborhood where regions look for touching shapes.
    const math::Rect2D own = cellBounds(column, row);
    math::Rect2D bounds = value.full ? own : math::Geometry2D::bounds(value.outlines.empty() ? std::span<const math::Vec2>{} : value.outlines.front());
    for (const math::Polygon2D::Outline& outline : value.outlines) {
        bounds = bounds.merged(math::Geometry2D::bounds(outline));
    }

    if (isSolid(value)) {
        const float over = std::max({(own.getLeft() - bounds.getLeft()) / cellSize.x, (bounds.getRight() - own.getRight()) / cellSize.x, (own.getTop() - bounds.getTop()) / cellSize.y, (bounds.getBottom() - own.getBottom()) / cellSize.y});
        extent = std::max(extent, static_cast<int>(std::ceil(over - kTouch)));
    }

    Stored& stored = cells.emplace(cell, Stored{.cell = std::move(value), .bounds = bounds}).first->second;
    for (const CollisionShape2D::Child& part : stored.cell.parts) {
        attach(part, stored.children);
    }
}

void TileLayerCollision2D::attach(const CollisionShape2D::Child& child, std::vector<std::uint64_t>& children) {
    attached.push_back({.id = nextChild, .shape = child.shape});
    arriving.push_back(child);
    children.push_back(nextChild++);
}

void TileLayerCollision2D::detach(std::vector<std::uint64_t>& children) {
    departing.insert(departing.end(), children.begin(), children.end());
    children.clear();
}

void TileLayerCollision2D::update() {
    if (changed.empty()) {
        return;
    }

    // The regions near a changed cell may split or join, so they are traced again from all of their cells, once however many of them changed.
    std::vector<std::int64_t> seeds;
    const int reach = getReach();
    for (const std::int64_t cell : changed) {
        seeds.push_back(cell);
        for (int row = rowOf(cell) - reach; row <= rowOf(cell) + reach; ++row) {
            for (int column = columnOf(cell) - reach; column <= columnOf(cell) + reach; ++column) {
                const auto found = regionOf.find(key(column, row));
                if (found == regionOf.end()) {
                    continue;
                }

                const std::size_t index = found->second;
                seeds.insert(seeds.end(), regions[index].cells.begin(), regions[index].cells.end());
                release(index);
            }
        }
    }

    changed.clear();

    for (const std::int64_t seed : seeds) {
        gather(seed);
    }

    for (const auto& [points, child] : leaving) {
        departing.push_back(child);
    }

    leaving.clear();
    changeBody();
}

// A child that came and went since the last change never reaches the body.
void TileLayerCollision2D::changeBody() {
    std::ranges::sort(departing);
    std::vector<std::uint32_t> removed;
    std::vector<CollisionShape2D::Child> added;
    std::vector<Attached> kept;
    kept.reserve(attached.size() - departing.size());
    const std::size_t standing = attached.size() - arriving.size();
    auto next = departing.begin();
    for (std::size_t place = 0; place < attached.size(); ++place) {
        Attached& child = attached[place];
        const bool leaves = next != departing.end() && *next == child.id;
        next += leaves ? 1 : 0;
        if (place >= standing && !leaves) {
            added.push_back(std::move(arriving[place - standing]));
        } else if (place < standing && leaves) {
            removed.push_back(child.index);
        } else if (place < standing) {
            child.index -= static_cast<std::uint32_t>(removed.size());
        }

        if (!leaves) {
            kept.push_back(std::move(child));
        }
    }

    departing.clear();
    arriving.clear();
    attached = std::move(kept);
    if (removed.empty() && added.empty()) {
        return;
    }

    auto index = static_cast<std::uint32_t>(body.changeChildren(removed, added));
    for (std::size_t place = attached.size() - added.size(); place < attached.size(); ++place) {
        attached[place].index = index++;
    }
}

void TileLayerCollision2D::release(std::size_t index) {
    Region& region = regions[index];
    for (const std::uint64_t child : region.children) {
        leaving.emplace(hash(std::ranges::lower_bound(attached, child, {}, &Attached::id)->shape->getGeometry()), child);
    }

    region.children.clear();
    for (const std::int64_t cell : region.cells) {
        regionOf.erase(cell);
    }

    region.cells.clear();
    freeRegions.push_back(index);
}

void TileLayerCollision2D::gather(std::int64_t seed) {
    const auto start = cells.find(seed);
    if (start == cells.end() || !isSolid(start->second.cell) || regionOf.contains(seed)) {
        return;
    }

    std::size_t index = regions.size();
    if (freeRegions.empty()) {
        regions.emplace_back();
    } else {
        index = freeRegions.back();
        freeRegions.pop_back();
    }

    // The region grows over every solid cell nearby whose shapes touch the shapes of a cell already in it.
    Region& region = regions[index];
    region.cells.push_back(seed);
    regionOf.emplace(seed, index);
    const int reach = getReach();
    for (std::size_t next = 0; next < region.cells.size(); ++next) {
        const std::int64_t cell = region.cells[next];
        const math::Rect2D near = cells.at(cell).bounds.expanded(kTouch);
        for (int row = rowOf(cell) - reach; row <= rowOf(cell) + reach; ++row) {
            for (int column = columnOf(cell) - reach; column <= columnOf(cell) + reach; ++column) {
                const std::int64_t neighbor = key(column, row);
                const auto found = cells.find(neighbor);
                if (found == cells.end() || !isSolid(found->second.cell) || regionOf.contains(neighbor) || !near.intersects(found->second.bounds)) {
                    continue;
                }

                regionOf.emplace(neighbor, index);
                region.cells.push_back(neighbor);
            }
        }
    }

    build(region);
}

std::vector<math::Polygon2D::Outline> TileLayerCollision2D::traceFullCells(std::span<const std::int64_t> full) const {
    std::vector<Edge> edges;
    std::unordered_map<std::int64_t, std::array<int, 2>> starts;
    for (const std::int64_t cell : full) {
        const int column = columnOf(cell);
        const int row = rowOf(cell);
        const std::array<std::int64_t, 4> corners{key(column, row), key(column + 1, row), key(column + 1, row + 1), key(column, row + 1)};
        for (int direction = 0; direction < 4; ++direction) {
            const int outsideColumn = column + kSteps[static_cast<std::size_t>((direction + 3) % 4)][0];
            const int outsideRow = row + kSteps[static_cast<std::size_t>((direction + 3) % 4)][1];
            if (isFull(outsideColumn, outsideRow)) {
                continue;
            }

            const std::int64_t first = corners[static_cast<std::size_t>(direction)];
            auto& slots = starts.try_emplace(first, std::array<int, 2>{-1, -1}).first->second;
            slots[slots[0] < 0 ? 0 : 1] = static_cast<int>(edges.size());
            edges.push_back({.start = first, .end = corners[static_cast<std::size_t>((direction + 1) % 4)], .direction = direction});
        }
    }

    std::vector<math::Polygon2D::Outline> outlines;
    for (std::size_t first = 0; first < edges.size(); ++first) {
        if (edges[first].traced) {
            continue;
        }

        math::Polygon2D::Outline outline;
        int incoming = edges[first].direction;
        std::size_t current = first;
        do {
            Edge& edge = edges[current];
            edge.traced = true;
            if (edge.direction != incoming || current == first) {
                outline.push_back({origin.x + static_cast<float>(columnOf(edge.start)) * cellSize.x, origin.y + static_cast<float>(rowOf(edge.start)) * cellSize.y});
            }

            incoming = edge.direction;

            // Where two cells touch only at a corner, the right turn keeps each outline around its own cells, so outlines never cross themselves.
            const std::array<int, 2>& next = starts.at(edge.end);
            current = static_cast<std::size_t>(next[1] >= 0 && edges[static_cast<std::size_t>(next[0])].direction != (edge.direction + 1) % 4 ? next[1] : next[0]);
        } while (current != first);

        // The first corner lies on a straight side when the outline ends with the direction it started with.
        if (incoming == edges[first].direction) {
            outline.erase(outline.begin());
        }

        outlines.push_back(std::move(outline));
    }

    return outlines;
}

void TileLayerCollision2D::build(Region& region) {
    std::vector<std::int64_t> full;
    std::vector<math::Polygon2D::Outline> partial;
    for (const std::int64_t cell : region.cells) {
        const Cell& stored = cells.at(cell).cell;
        if (stored.full) {
            full.push_back(cell);
        }

        partial.insert(partial.end(), stored.outlines.begin(), stored.outlines.end());
    }

    std::vector<math::Polygon2D::Outline> outlines = traceFullCells(full);
    if (!partial.empty()) {
        outlines = math::Polygon2D::unite(outlines, partial);
    }

    for (const math::Polygon2D::Outline& outline : outlines) {
        math::Polygon2D::Outline points = math::Polygon2D::simplify(outline, kStraightness);
        if (points.size() >= 3) {
            place(std::move(points), region);
        }
    }
}

// An outline that stays within a block is one loop. A longer one is cut where it leaves a block into open chains that know how the outline goes on, so a change of a cell makes only the chains near it again, and what rests on the others sleeps on with its contacts.
void TileLayerCollision2D::place(math::Polygon2D::Outline points, Region& region) {
    const math::Vec2 block = cellSize * static_cast<float>(kBlock);
    const math::Rect2D bounds = math::Geometry2D::bounds(points);
    const math::Vec2 margin = cellSize * kCutMargin;
    // clang-format off
    const auto blockOf = [&](math::Vec2 point, math::Vec2 inset) {
        const math::Vec2 place = (point - origin + inset) / block;
        return math::Vec2{std::floor(place.x), std::floor(place.y)};
    };
    // clang-format on
    if (blockOf(bounds.getMin(), margin) != blockOf(bounds.getMax(), -margin)) {
        placePieces(points, region);
        return;
    }

    // The outline starts at the corner that the cells were gathered from, so it turns to its first corner from the top before it is compared.
    std::ranges::rotate(points, std::ranges::min_element(points, [](math::Vec2 lhs, math::Vec2 rhs) { return lhs.y != rhs.y ? lhs.y < rhs.y : lhs.x < rhs.x; }));

    // A chain loop needs four corners, so a lone triangle stays a polygon.
    if (points.size() == 3) {
        place(CollisionShape2D::Polygon{.points = std::move(points)}, region);
    } else {
        place(CollisionShape2D::Chain{.points = std::move(points), .loop = true}, region);
    }
}

void TileLayerCollision2D::placePieces(std::span<const math::Vec2> outline, Region& region) {
    std::vector<math::Vec2> points;
    std::vector<std::size_t> cuts;
    for (std::size_t index = 0; index < outline.size(); ++index) {
        const math::Vec2 from = outline[index];
        const math::Vec2 to = outline[(index + 1) % outline.size()];
        if (isOnBlockLine(from)) {
            cuts.push_back(points.size());
        }

        points.push_back(from);
        for (const math::Vec2 crossing : crossBlockLines(from, to)) {
            cuts.push_back(points.size());
            points.push_back(crossing);
        }
    }

    // Only the way that the outline takes past an end smooths the joint there, so the ghosts stand a cell away and stay when the outline changes farther off.
    const float reach = std::min(cellSize.x, cellSize.y);
    const std::size_t count = points.size();
    // clang-format off
    const auto ghostOf = [&](std::size_t end, std::size_t next) {
        const math::Vec2 way = points[next % count] - points[end % count];
        return points[end % count] + way * (reach / way.getLength());
    };
    // clang-format on
    for (std::size_t index = 0; index < cuts.size(); ++index) {
        const std::size_t first = cuts[index];
        const std::size_t length = (cuts[(index + 1) % cuts.size()] + count - first - 1) % count + 1;
        CollisionShape2D::Chain chain{.ghosts = CollisionShape2D::Chain::Ghosts{.before = ghostOf(first, first + count - 1), .after = ghostOf(first + length, first + length + 1)}};
        chain.points.reserve(length + 1);
        for (std::size_t step = 0; step <= length; ++step) {
            chain.points.push_back(points[(first + step) % count]);
        }

        place(std::move(chain), region);
    }
}

bool TileLayerCollision2D::isOnBlockLine(math::Vec2 point) const noexcept {
    const math::Vec2 place = (point - origin) / (cellSize * static_cast<float>(kBlock));
    const float margin = kCutMargin / static_cast<float>(kBlock);
    return std::fabs(place.x - std::round(place.x)) <= margin || std::fabs(place.y - std::round(place.y)) <= margin;
}

// A crossing close to a corner or to another crossing is left out, since the segments of a chain need a length.
std::vector<math::Vec2> TileLayerCollision2D::crossBlockLines(math::Vec2 from, math::Vec2 to) const {
    const math::Vec2 block = cellSize * static_cast<float>(kBlock);
    const math::Vec2 way = to - from;
    std::vector<std::pair<float, math::Vec2>> found;
    // clang-format off
    const auto cross = [&](float start, float length, float corner, float size, auto place) {
        const float low = std::min(start, start + length);
        const float high = std::max(start, start + length);
        for (float line = std::ceil((low - corner) / size); corner + line * size < high; line += 1.0F) {
            const float at = corner + line * size;
            const float share = length != 0.0F ? (at - start) / length : 0.0F;
            if (share > 0.0F && share < 1.0F) {
                found.emplace_back(share, place(at, share));
            }
        }
    };
    // clang-format on
    cross(from.x, way.x, origin.x, block.x, [&](float at, float share) { return math::Vec2{at, from.y + way.y * share}; });
    cross(from.y, way.y, origin.y, block.y, [&](float at, float share) { return math::Vec2{from.x + way.x * share, at}; });
    std::ranges::sort(found, {}, &std::pair<float, math::Vec2>::first);

    const float gap = std::min(cellSize.x, cellSize.y) * kCutMargin;
    std::vector<math::Vec2> crossings;
    math::Vec2 last = from;
    for (const auto& [share, point] : found) {
        if (math::Vec2::distance(last, point) > gap && math::Vec2::distance(point, to) > gap) {
            crossings.push_back(point);
            last = point;
        }
    }

    return crossings;
}

void TileLayerCollision2D::place(CollisionShape2D::Geometry geometry, Region& region) {
    const auto [first, last] = leaving.equal_range(hash(geometry));
    for (auto kept = first; kept != last; ++kept) {
        const std::uint64_t child = kept->second;
        if (isSame(std::ranges::lower_bound(attached, child, {}, &Attached::id)->shape->getGeometry(), geometry)) {
            region.children.push_back(child);
            leaving.erase(kept);
            return;
        }
    }

    attach({.shape = CollisionShape2D::make(std::move(geometry))}, region.children);
}

std::uint64_t TileLayerCollision2D::hash(const CollisionShape2D::Geometry& geometry) noexcept {
    core::Fnv1a<std::uint64_t> value;
    for (const math::Vec2 point : getPoints(geometry)) {
        value.mix(std::uint64_t{std::bit_cast<std::uint32_t>(point.x)} << 32U | std::bit_cast<std::uint32_t>(point.y));
    }

    return value.getValue();
}

bool TileLayerCollision2D::isSame(const CollisionShape2D::Geometry& first, const CollisionShape2D::Geometry& second) noexcept {
    const auto* chain = std::get_if<CollisionShape2D::Chain>(&first);
    const auto* other = std::get_if<CollisionShape2D::Chain>(&second);
    return (chain == nullptr) == (other == nullptr) && (chain == nullptr || (chain->loop == other->loop && chain->ghosts == other->ghosts)) && std::ranges::equal(getPoints(first), getPoints(second));
}

std::span<const math::Vec2> TileLayerCollision2D::getPoints(const CollisionShape2D::Geometry& geometry) {
    const auto* chain = std::get_if<CollisionShape2D::Chain>(&geometry);
    return chain != nullptr ? chain->points : std::get<CollisionShape2D::Polygon>(geometry).points;
}

} // namespace haylen::physics2d
