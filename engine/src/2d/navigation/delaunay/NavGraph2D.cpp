#include "2d/navigation/delaunay/NavGraph2D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

#include "haylen/math/Geometry2D.hpp"

namespace haylen::navigation2d::delaunay {

std::optional<std::uint64_t> NavGraph2D::findBorderLine(math::Vec2 min, math::Vec2 max, math::Vec2 start, math::Vec2 end) noexcept {
    const float tolerance = std::max(max.x - min.x, max.y - min.y) * 1e-5F;
    // clang-format off
    const auto onLine = [tolerance](float lhs, float rhs, float line) { return std::fabs(lhs - line) <= tolerance && std::fabs(rhs - line) <= tolerance; };
    // clang-format on

    // A vertical line keeps the bit above the 32 bits of its coordinate, so the lines of both axes never share a key.
    for (const float x : {min.x, max.x}) {
        if (onLine(start.x, end.x, x)) {
            return (std::uint64_t{1} << 32U) | std::bit_cast<std::uint32_t>(x);
        }
    }
    for (const float y : {min.y, max.y}) {
        if (onLine(start.y, end.y, y)) {
            return std::uint64_t{std::bit_cast<std::uint32_t>(y)};
        }
    }

    return std::nullopt;
}

math::Vec2 NavGraph2D::pointOnLine(std::uint64_t line, float along) noexcept {
    const float coordinate = std::bit_cast<float>(static_cast<std::uint32_t>(line & 0xFFFFFFFFU));
    return (line >> 32U) != 0 ? math::Vec2{coordinate, along} : math::Vec2{along, coordinate};
}

float NavGraph2D::alongLine(std::uint64_t line, math::Vec2 point) noexcept {
    return (line >> 32U) != 0 ? point.y : point.x;
}

void NavGraph2D::build(std::span<const NavTile2D::Mesh> tiles, std::span<const MeshLink2D> links, const math::Rect2D& bounds) {
    nodes.clear();
    edges.clear();
    walls.clear();
    areaBorders.clear();
    tileFirstNodes.clear();
    tileGenerations.clear();

    std::vector<Pending> pending;
    std::vector<BorderSide> borders;
    for (std::size_t tile = 0; tile < tiles.size(); ++tile) {
        const NavTile2D::Mesh& mesh = tiles[tile];
        const auto first = static_cast<std::uint32_t>(nodes.size());
        tileFirstNodes.push_back(first);
        tileGenerations.push_back(mesh.generation);

        for (std::size_t index = 0; index < mesh.triangles.size(); ++index) {
            const NavTile2D::Triangle& triangle = mesh.triangles[index];
            const std::array<math::Vec2, 3> corners{mesh.vertices[triangle.vertices[0]], mesh.vertices[triangle.vertices[1]], mesh.vertices[triangle.vertices[2]]};
            nodes.push_back({.corners = corners, .tile = static_cast<std::uint32_t>(tile), .triangle = static_cast<std::uint32_t>(index), .firstEdge = 0, .edgeCount = 0, .area = triangle.area});
        }

        for (std::size_t index = 0; index < mesh.triangles.size(); ++index) {
            const auto node = static_cast<std::uint32_t>(first + index);
            const std::array<math::Vec2, 3>& corners = nodes[node].corners;
            for (std::uint8_t side = 0; side < 3; ++side) {
                const math::Vec2 start = corners[side];
                const math::Vec2 end = corners[(side + 1U) % 3U];
                const std::int32_t neighbor = mesh.triangles[index].neighbors[side];
                if (neighbor >= 0) {
                    pending.push_back({.from = node, .edge = {.to = first + static_cast<std::uint32_t>(neighbor), .link = 0, .side = side, .area = 0, .right = start, .left = end}});
                } else if (const std::optional<std::uint64_t> line = findBorderLine(mesh.min, mesh.max, start, end)) {
                    const float from = alongLine(*line, start);
                    const float to = alongLine(*line, end);
                    borders.push_back({.line = *line, .low = std::min(from, to), .high = std::max(from, to), .node = node, .side = side});
                } else {
                    walls.push_back({start, end});
                }
            }
        }
    }
    tileFirstNodes.push_back(static_cast<std::uint32_t>(nodes.size()));

    std::vector<math::Rect2D> boxes;
    boxes.reserve(nodes.size());
    for (const Node& node : nodes) {
        boxes.push_back(math::Geometry2D::bounds(node.corners));
    }
    nodeGrid.build(boxes, bounds);

    connectBorders(borders, pending);
    connectLinks(links, pending);

    // The edges of each node lie together in the order they were found, which keeps every search the same from run to run.
    std::ranges::stable_sort(pending, {}, &Pending::from);
    edges.reserve(pending.size());
    for (const Pending& entry : pending) {
        Node& node = nodes[entry.from];
        if (node.edgeCount == 0) {
            node.firstEdge = static_cast<std::uint32_t>(edges.size());
        }
        ++node.edgeCount;
        edges.push_back(entry.edge);

        // Both triangles hold an edge across their border, and one of them adds it.
        const std::uint8_t area = nodes[entry.from].area;
        const std::uint8_t otherArea = nodes[entry.edge.to].area;
        if (entry.edge.link == 0 && entry.from < entry.edge.to && area != otherArea) {
            areaBorders.push_back({.side = {entry.edge.right, entry.edge.left}, .left = area, .right = otherArea});
        }
    }

    // clang-format off
    const auto addBox = [&boxes](const math::Segment2D& side) {
        boxes.push_back(math::Rect2D::fromMinMax(math::Vec2::min(side.start, side.end), math::Vec2::max(side.start, side.end)));
    };
    // clang-format on
    boxes.clear();
    for (const math::Segment2D& wall : walls) {
        addBox(wall);
    }
    wallGrid.build(boxes, bounds);

    boxes.clear();
    for (const AreaBorder& border : areaBorders) {
        addBox(border.side);
    }
    borderGrid.build(boxes, bounds);
}

void NavGraph2D::connectBorders(std::vector<BorderSide>& borders, std::vector<Pending>& pending) {
    std::ranges::sort(borders, [](const BorderSide& lhs, const BorderSide& rhs) { return lhs.line != rhs.line ? lhs.line < rhs.line : lhs.low < rhs.low; });

    // clang-format off
    const auto addEdge = [&](const BorderSide& from, const BorderSide& to, float low, float high) {
        const std::array<math::Vec2, 3>& corners = nodes[from.node].corners;
        const math::Vec2 lowPoint = pointOnLine(from.line, low);
        const math::Vec2 highPoint = pointOnLine(from.line, high);
        const bool lowFirst = math::Vec2::distanceSquared(lowPoint, corners[from.side]) <= math::Vec2::distanceSquared(highPoint, corners[from.side]);
        pending.push_back({.from = from.node, .edge = {.to = to.node, .link = 0, .side = from.side, .area = 0, .right = lowFirst ? lowPoint : highPoint, .left = lowFirst ? highPoint : lowPoint}});
    };
    // clang-format on

    // Sides of two tiles that overlap along a line meet across it, and every part of a side that meets nothing is a wall.
    std::vector<std::pair<std::size_t, std::pair<float, float>>> covered;
    for (std::size_t index = 0; index < borders.size(); ++index) {
        const BorderSide& current = borders[index];
        for (std::size_t other = index + 1; other < borders.size() && borders[other].line == current.line && borders[other].low < current.high; ++other) {
            const BorderSide& next = borders[other];
            const float low = std::max(current.low, next.low);
            const float high = std::min(current.high, next.high);
            if (nodes[current.node].tile == nodes[next.node].tile || high - low <= kEdgeTolerance) {
                continue;
            }

            addEdge(current, next, low, high);
            addEdge(next, current, low, high);
            covered.push_back({index, {low, high}});
            covered.push_back({other, {low, high}});
        }
    }

    std::ranges::sort(covered);
    std::size_t cursor = 0;
    for (std::size_t index = 0; index < borders.size(); ++index) {
        const BorderSide& border = borders[index];
        const std::array<math::Vec2, 3>& corners = nodes[border.node].corners;
        const bool rising = alongLine(border.line, corners[border.side]) <= alongLine(border.line, corners[(border.side + 1U) % 3U]);
        // clang-format off
        const auto addWall = [&](float low, float high) {
            if (high - low > kEdgeTolerance) {
                const math::Vec2 lowPoint = pointOnLine(border.line, low);
                const math::Vec2 highPoint = pointOnLine(border.line, high);
                walls.push_back(rising ? math::Segment2D{lowPoint, highPoint} : math::Segment2D{highPoint, lowPoint});
            }
        };
        // clang-format on

        float reached = border.low;
        for (; cursor < covered.size() && covered[cursor].first == index; ++cursor) {
            addWall(reached, covered[cursor].second.first);
            reached = std::max(reached, covered[cursor].second.second);
        }
        addWall(reached, border.high);
    }
}

void NavGraph2D::connectLinks(std::span<const MeshLink2D> links, std::vector<Pending>& pending) {
    const NavQueryFilter2D everything;
    std::vector<std::uint32_t> found;
    for (const MeshLink2D& entry : links) {
        const NavLink2D& link = entry.link;
        const math::Vec2 reach{link.radius, link.radius};
        const std::optional<Nearest> start = findNearest(link.start, reach, everything, found);
        const std::optional<Nearest> end = findNearest(link.end, reach, everything, found);
        if (!start || !end || math::Vec2::distance(start->point, link.start) > link.radius || math::Vec2::distance(end->point, link.end) > link.radius) {
            continue;
        }

        pending.push_back({.from = start->node, .edge = {.to = end->node, .link = entry.id, .side = 3, .area = entry.area, .right = start->point, .left = end->point}});
        if (link.bidirectional) {
            pending.push_back({.from = end->node, .edge = {.to = start->node, .link = entry.id, .side = 3, .area = entry.area, .right = end->point, .left = start->point}});
        }
    }
}

std::uint64_t NavGraph2D::getReference(std::uint32_t node) const noexcept {
    const Node& current = nodes[node];
    return (std::uint64_t{current.tile} << 40U) | (std::uint64_t{tileGenerations[current.tile]} << 24U) | current.triangle;
}

std::uint32_t NavGraph2D::findReference(std::uint64_t reference) const noexcept {
    const auto tile = static_cast<std::size_t>(reference >> 40U);
    if (tile >= tileGenerations.size() || ((reference >> 24U) & 0xFFFFU) != tileGenerations[tile]) {
        return kNoNode;
    }

    const std::uint64_t node = tileFirstNodes[tile] + (reference & 0xFFFFFFU);
    return node < tileFirstNodes[tile + 1] ? static_cast<std::uint32_t>(node) : kNoNode;
}

bool NavGraph2D::isInside(std::uint32_t node, math::Vec2 point) const noexcept {
    const std::array<math::Vec2, 3>& corners = nodes[node].corners;
    for (std::size_t side = 0; side < 3; ++side) {
        const math::Vec2 start = corners[side];
        const math::Vec2 edge = corners[(side + 1) % 3] - start;
        if (math::Vec2::cross(edge, point - start) < -kEdgeTolerance * edge.getLength()) {
            return false;
        }
    }

    return true;
}

math::Vec2 NavGraph2D::getClosestPoint(std::uint32_t node, math::Vec2 point) const noexcept {
    if (isInside(node, point)) {
        return point;
    }

    const std::array<math::Vec2, 3>& corners = nodes[node].corners;
    math::Vec2 closest = corners[0];
    float closestDistance = std::numeric_limits<float>::infinity();
    for (std::size_t side = 0; side < 3; ++side) {
        const math::Vec2 candidate = math::Geometry2D::closestPoint({corners[side], corners[(side + 1) % 3]}, point);
        const float distance = math::Vec2::distanceSquared(candidate, point);
        if (distance < closestDistance) {
            closestDistance = distance;
            closest = candidate;
        }
    }

    return closest;
}

float NavGraph2D::getArea(std::uint32_t node) const noexcept {
    const std::array<math::Vec2, 3>& corners = nodes[node].corners;
    return std::fabs(math::Vec2::cross(corners[1] - corners[0], corners[2] - corners[0])) * 0.5F;
}

std::uint32_t NavGraph2D::findNode(math::Vec2 point, const NavQueryFilter2D& filter) const noexcept {
    for (const std::uint32_t node : nodeGrid.at(point)) {
        if (!filter.isExcluded(nodes[node].area) && isInside(node, point)) {
            return node;
        }
    }

    return kNoNode;
}

std::optional<NavGraph2D::Nearest> NavGraph2D::findNearest(math::Vec2 point, math::Vec2 extents, const NavQueryFilter2D& filter, std::vector<std::uint32_t>& found) const {
    if (const std::uint32_t node = findNode(point, filter); node != kNoNode) {
        return Nearest{.node = node, .point = point};
    }

    nodeGrid.collect(math::Rect2D::fromMinMax(point - extents, point + extents), found);
    std::optional<Nearest> nearest;
    float nearestDistance = std::numeric_limits<float>::infinity();
    for (const std::uint32_t node : found) {
        if (filter.isExcluded(nodes[node].area)) {
            continue;
        }

        const math::Vec2 candidate = getClosestPoint(node, point);
        const math::Vec2 offset = candidate - point;
        const float distance = offset.getLengthSquared();
        if (std::fabs(offset.x) <= extents.x && std::fabs(offset.y) <= extents.y && distance < nearestDistance) {
            nearestDistance = distance;
            nearest = Nearest{.node = node, .point = candidate};
        }
    }

    return nearest;
}

void NavGraph2D::collectWalls(const math::Rect2D& area, std::vector<std::uint32_t>& found) const {
    wallGrid.collect(area, found);
}

void NavGraph2D::collectAreaBorders(const math::Rect2D& area, std::vector<std::uint32_t>& found) const {
    borderGrid.collect(area, found);
}

} // namespace haylen::navigation2d::delaunay
