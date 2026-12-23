#include "2d/navigation/delaunay/NavMeshQuery2D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::navigation2d::delaunay {

const NavQueryFilter2D NavMeshQuery2D::kDefaultFilter{};

const NavQueryFilter2D& NavMeshQuery2D::getFilter(const NavMesh2D::QueryOptions& options) noexcept {
    return options.filter != nullptr ? *options.filter : kDefaultFilter;
}

bool NavMeshQuery2D::isWorse(const OpenNode& lhs, const OpenNode& rhs) noexcept {
    return lhs.estimate != rhs.estimate ? lhs.estimate > rhs.estimate : lhs.node > rhs.node;
}

float NavMeshQuery2D::area(math::Vec2 a, math::Vec2 b, math::Vec2 c) noexcept {
    return math::Vec2::cross(c - a, b - a);
}

NavMesh2D::Location NavMeshQuery2D::locate(const NavGraph2D& graph, std::uint32_t node, math::Vec2 point) const {
    return {.position = point, .polygon = graph.getReference(node), .area = graph.getNodes()[node].area};
}

void NavMeshQuery2D::beginSearch(const NavGraph2D& graph) {
    const std::size_t count = graph.getNodes().size();
    if (visits.size() < count) {
        visits.resize(count, 0);
        scores.resize(count);
        parentEdges.resize(count);
        parents.resize(count);
        entries.resize(count);
    }
    if (clearanceVisits.size() < graph.getEdgeCount()) {
        clearanceVisits.resize(graph.getEdgeCount(), 0);
        clearances.resize(graph.getEdgeCount());
    }

    // Each search stamps the triangles it opens with `visit` and the ones it settles with `visit + 1`.
    visit += 2;
    if (visit < 2) {
        std::ranges::fill(visits, 0U);
        std::ranges::fill(clearanceVisits, 0U);
        visit = 2;
    }
}

std::optional<std::pair<float, float>> NavMeshQuery2D::findBlock(math::Vec2 start, math::Vec2 direction, const math::Segment2D& wall, float radius) noexcept {
    // The points closer than the radius to a wall form a capsule, which is convex, so the part of a line inside it is the span of its parts inside the two circles and the band between them.
    float low = std::numeric_limits<float>::infinity();
    float high = -std::numeric_limits<float>::infinity();
    const float squared = direction.getLengthSquared();
    for (const math::Vec2 center : {wall.start, wall.end}) {
        const math::Vec2 offset = start - center;
        const float half = math::Vec2::dot(direction, offset);
        const float discriminant = half * half - squared * (offset.getLengthSquared() - radius * radius);
        if (discriminant > 0.0F) {
            const float root = std::sqrt(discriminant);
            low = std::min(low, (-half - root) / squared);
            high = std::max(high, (-half + root) / squared);
        }
    }

    const math::Vec2 along = wall.end - wall.start;
    const float length = along.getLength();
    if (length > 0.0F) {
        const math::Vec2 axis = along / length;
        const math::Vec2 offset = start - wall.start;
        float bandLow = -std::numeric_limits<float>::infinity();
        float bandHigh = std::numeric_limits<float>::infinity();
        // clang-format off
        const auto clip = [&](float base, float slope, float minimum, float maximum) {
            if (std::fabs(slope) <= std::numeric_limits<float>::epsilon()) {
                if (base < minimum || base > maximum) {
                    bandLow = 1.0F;
                    bandHigh = 0.0F;
                }
                return;
            }

            const float first = (minimum - base) / slope;
            const float second = (maximum - base) / slope;
            bandLow = std::max(bandLow, std::min(first, second));
            bandHigh = std::min(bandHigh, std::max(first, second));
        };
        // clang-format on
        clip(math::Vec2::dot(offset, axis), math::Vec2::dot(direction, axis), 0.0F, length);
        clip(math::Vec2::cross(axis, offset), math::Vec2::cross(axis, direction), -radius, radius);
        if (bandLow < bandHigh) {
            low = std::min(low, bandLow);
            high = std::max(high, bandHigh);
        }
    }

    if (!(low < high) || high <= 0.0F || low >= 1.0F) {
        return std::nullopt;
    }

    return std::pair{std::max(low, 0.0F), std::min(high, 1.0F)};
}

NavMeshQuery2D::Clearance NavMeshQuery2D::getClearance(const NavGraph2D& graph, std::uint32_t edge, float radius) {
    const NavGraph2D::Edge& current = graph.getEdge(edge);
    if (radius <= 0.0F) {
        return {.open = true, .right = current.right, .left = current.left, .rightCorner = current.right, .leftCorner = current.left, .rightRadius = 0.0F, .leftRadius = 0.0F};
    }
    if (clearanceVisits[edge] == visit) {
        return clearances[edge];
    }

    // The walls cut the edge into parts an agent of the radius passes, and the widest of them is the one the path takes.
    const math::Vec2 direction = current.left - current.right;
    const float length = direction.getLength();
    const math::Rect2D reach = math::Rect2D::fromMinMax(math::Vec2::min(current.right, current.left), math::Vec2::max(current.right, current.left)).expanded(radius);
    graph.collectWalls(reach, found);
    blocks.clear();
    const std::vector<math::Segment2D>& walls = graph.getWalls();
    for (const std::uint32_t wall : found) {
        if (const std::optional<std::pair<float, float>> block = findBlock(current.right, direction, walls[wall], radius - NavGraph2D::kEdgeTolerance)) {
            blocks.push_back({.low = block->first, .high = block->second, .wall = wall});
        }
    }
    std::ranges::sort(blocks, {}, &Block::low);

    float bestLow = 0.0F;
    float bestHigh = 0.0F;
    std::uint32_t bestLowWall = kNoEdge;
    std::uint32_t bestHighWall = kNoEdge;
    float reached = 0.0F;
    std::uint32_t reachedWall = kNoEdge;
    // clang-format off
    const auto consider = [&](float low, float high, std::uint32_t highWall) {
        if (high - low > bestHigh - bestLow) {
            bestLow = low;
            bestHigh = high;
            bestLowWall = reachedWall;
            bestHighWall = highWall;
        }
    };
    // clang-format on
    for (const Block& block : blocks) {
        if (block.low > reached) {
            consider(reached, block.low, block.wall);
        }
        if (block.high > reached) {
            reached = block.high;
            reachedWall = block.wall;
        }
    }
    if (reached < 1.0F) {
        consider(reached, 1.0F, kNoEdge);
    }

    Clearance& clearance = clearances[edge];
    clearanceVisits[edge] = visit;
    clearance = {};
    if ((bestHigh - bestLow) * length <= NavGraph2D::kEdgeTolerance) {
        return clearance;
    }

    clearance.open = true;
    clearance.right = current.right + direction * bestLow;
    clearance.left = current.right + direction * bestHigh;
    clearance.rightCorner = bestLowWall == kNoEdge ? clearance.right : math::Geometry2D::closestPoint(walls[bestLowWall], clearance.right);
    clearance.leftCorner = bestHighWall == kNoEdge ? clearance.left : math::Geometry2D::closestPoint(walls[bestHighWall], clearance.left);
    clearance.rightRadius = bestLowWall == kNoEdge ? 0.0F : radius;
    clearance.leftRadius = bestHighWall == kNoEdge ? 0.0F : radius;
    return clearance;
}

bool NavMeshQuery2D::hasRoom(math::Vec2 spot, float radius) const noexcept {
    return std::ranges::none_of(nearWalls, [&](const math::Segment2D& wall) { return math::Geometry2D::distanceToSegment(wall, spot) < radius - NavGraph2D::kEdgeTolerance; });
}

bool NavMeshQuery2D::canStep(math::Vec2 from, math::Vec2 to) const noexcept {
    // clang-format off
    return std::ranges::none_of(nearWalls, [&](const math::Segment2D& wall) {
        const std::optional<math::Vec2> crossing = math::Geometry2D::intersection({from, to}, wall);
        return crossing && math::Vec2::distance(*crossing, from) > NavGraph2D::kEdgeTolerance;
    });
    // clang-format on
}

void NavMeshQuery2D::addCrossings(const math::Segment2D& piece, math::Vec2 center, float radius, std::vector<math::Vec2>& crossings) {
    const math::Vec2 direction = piece.end - piece.start;
    const float length = direction.getLength();
    if (length <= 0.0F) {
        return;
    }

    const math::Vec2 along = direction / length;
    const math::Vec2 offset = piece.start - center;
    const float middle = -math::Vec2::dot(along, offset);
    const float squared = middle * middle - offset.getLengthSquared() + radius * radius;
    if (squared < 0.0F) {
        return;
    }

    for (const float travel : {middle - std::sqrt(squared), middle + std::sqrt(squared)}) {
        if (travel >= 0.0F && travel <= length) {
            crossings.push_back(piece.start + along * travel);
        }
    }
}

void NavMeshQuery2D::addCrossings(math::Vec2 center, math::Vec2 other, float radius, std::vector<math::Vec2>& crossings) {
    const float half = math::Vec2::distance(center, other) * 0.5F;
    if (half <= 0.0F || half > radius) {
        return;
    }

    const math::Vec2 middle = (center + other) * 0.5F;
    const math::Vec2 across = (other - center).getNormalized().getPerpendicular() * std::sqrt(radius * radius - half * half);
    crossings.push_back(middle + across);
    crossings.push_back(middle - across);
}

std::optional<NavGraph2D::Nearest> NavMeshQuery2D::findRoom(const NavGraph2D& graph, const NavGraph2D::Nearest& point, float radius, const NavQueryFilter2D& filter) {
    if (radius <= 0.0F) {
        return point;
    }

    const float reach = radius * 2.0F;
    graph.collectWalls(math::Rect2D::fromCenter(point.point, math::Vec2{reach + radius, reach + radius} * 2.0F), found);
    nearWalls.clear();
    for (const std::uint32_t wall : found) {
        nearWalls.push_back(graph.getWalls()[wall]);
    }

    if (hasRoom(point.point, radius)) {
        return point;
    }

    // Every spot the radius away from the walls lies on the walls moved by the radius to their walkable side or on the circles of the radius around their ends. The closest one is the foot of the point on one of those pieces or a point where two of them cross.
    offsets.clear();
    spots.clear();
    for (const math::Segment2D& wall : nearWalls) {
        const math::Vec2 normal = (wall.end - wall.start).getNormalized().getPerpendicular() * radius;
        offsets.push_back({wall.start + normal, wall.end + normal});
    }

    for (std::size_t index = 0; index < offsets.size(); ++index) {
        const math::Vec2 corner = nearWalls[index].start;
        spots.push_back(math::Geometry2D::closestPoint(offsets[index], point.point));

        // A point right on the corner lies the radius away from every spot of the circle around it, and the feet on the moved walls are such spots already.
        if (point.point != corner) {
            spots.push_back(corner + (point.point - corner).getNormalized() * radius);
        }

        for (std::size_t other = index + 1; other < offsets.size(); ++other) {
            if (const std::optional<math::Vec2> crossing = math::Geometry2D::intersection(offsets[index], offsets[other])) {
                spots.push_back(*crossing);
            }

            addCrossings(offsets[index], nearWalls[other].start, radius, spots);
            addCrossings(offsets[other], corner, radius, spots);
            addCrossings(corner, nearWalls[other].start, radius, spots);
        }
    }

    std::optional<NavGraph2D::Nearest> room;
    float roomDistance = reach;
    for (const math::Vec2 spot : spots) {
        const float distance = math::Vec2::distance(point.point, spot);
        if (distance > roomDistance || !hasRoom(spot, radius)) {
            continue;
        }

        const std::uint32_t node = graph.findNode(spot, filter);
        if (node != NavGraph2D::kNoNode) {
            room = NavGraph2D::Nearest{.node = node, .point = spot};
            roomDistance = distance;
        }
    }

    if (!room || !canStep(point.point, room->point)) {
        return std::nullopt;
    }

    return room;
}

NavMeshQuery2D::Search NavMeshQuery2D::search(const NavGraph2D& graph, const NavGraph2D::Nearest& from, const NavGraph2D::Nearest& to, const NavMesh2D::QueryOptions& options) {
    const NavQueryFilter2D& filter = getFilter(options);
    const std::vector<NavGraph2D::Node>& nodes = graph.getNodes();
    beginSearch(graph);
    const std::uint32_t settled = visit + 1;
    // clang-format off
    const auto reset = [this, settled](std::uint32_t node) {
        if (visits[node] != visit && visits[node] != settled) {
            visits[node] = visit;
            scores[node] = std::numeric_limits<float>::infinity();
            parentEdges[node] = kNoEdge;
        }
    };
    // clang-format on

    reset(from.node);
    scores[from.node] = 0.0F;
    entries[from.node] = from.point;
    open.assign(1, {.estimate = math::Vec2::distance(from.point, to.point), .node = from.node});

    Search result{.last = from.node, .reached = false, .visited = 0};
    float closest = math::Vec2::distance(graph.getClosestPoint(from.node, to.point), to.point);
    while (!open.empty()) {
        std::ranges::pop_heap(open, &NavMeshQuery2D::isWorse);
        const OpenNode current = open.back();
        open.pop_back();
        if (visits[current.node] == settled) {
            continue;
        }

        visits[current.node] = settled;
        ++result.visited;
        const float distance = math::Vec2::distance(graph.getClosestPoint(current.node, to.point), to.point);
        if (distance < closest) {
            closest = distance;
            result.last = current.node;
        }
        if (current.node == to.node) {
            result.last = current.node;
            result.reached = true;
            break;
        }
        if (result.visited >= options.maxNodes) {
            break;
        }

        const float cost = filter.getCost(nodes[current.node].area);
        const std::uint32_t firstEdge = graph.getEdgeIndex(current.node);
        const std::span<const NavGraph2D::Edge> edges = graph.getEdges(current.node);
        for (std::size_t index = 0; index < edges.size(); ++index) {
            const NavGraph2D::Edge& edge = edges[index];
            if (filter.isExcluded(nodes[edge.to].area) || (edge.link != 0 && filter.isExcluded(edge.area))) {
                continue;
            }

            reset(edge.to);
            if (visits[edge.to] == settled) {
                continue;
            }

            // Corridors enter each triangle through the middle of the clear part of the shared edge, which keeps the search cheap and close to the true length, and a link costs its length in its own area.
            float score = scores[current.node];
            math::Vec2 entry;
            if (edge.link != 0) {
                score += math::Vec2::distance(entries[current.node], edge.right) * cost + math::Vec2::distance(edge.right, edge.left) * filter.getCost(edge.area);
                entry = edge.left;
            } else {
                const Clearance clearance = getClearance(graph, firstEdge + static_cast<std::uint32_t>(index), options.radius);
                if (!clearance.open) {
                    continue;
                }

                entry = (clearance.right + clearance.left) * 0.5F;
                score += math::Vec2::distance(entries[current.node], entry) * cost;
            }

            if (score < scores[edge.to]) {
                scores[edge.to] = score;
                parentEdges[edge.to] = firstEdge + static_cast<std::uint32_t>(index);
                parents[edge.to] = current.node;
                entries[edge.to] = entry;
                open.push_back({.estimate = score + math::Vec2::distance(entry, to.point), .node = edge.to});
                std::ranges::push_heap(open, &NavMeshQuery2D::isWorse);
            }
        }
    }

    return result;
}

void NavMeshQuery2D::addPoint(NavMesh2D::Path& path, math::Vec2 point) {
    if (path.points.empty() || path.points.back() != point) {
        path.points.push_back(point);
        path.links.push_back(0);
    }
}

// A turn on the point the line starts from, which an agent without a radius standing on a corner makes, has no line, and its corner lies on that point whatever the direction, so it takes none.
math::Vec2 NavMeshQuery2D::tangentDirection(math::Vec2 from, math::Vec2 to, float offset) {
    const math::Vec2 toward = to - from;
    if (toward.isZero()) {
        return {};
    }

    const float distance = toward.getLength();
    const float sine = distance > std::fabs(offset) ? offset / distance : std::copysign(1.0F, offset);
    return toward.getNormalized().rotated(-std::asin(sine));
}

void NavMeshQuery2D::pullString(const NavGraph2D& graph, math::Vec2 from, math::Vec2 to, std::size_t begin, std::size_t end, float radius, NavMesh2D::Path& path) {
    portals.assign(1, {.open = true, .right = from, .left = from, .rightCorner = from, .leftCorner = from, .rightRadius = 0.0F, .leftRadius = 0.0F});
    for (std::size_t step = begin; step < end; ++step) {
        portals.push_back(getClearance(graph, corridor[step], radius));
    }
    portals.push_back({.open = true, .right = to, .left = to, .rightCorner = to, .leftCorner = to, .rightRadius = 0.0F, .leftRadius = 0.0F});

    // A funnel from the apex tightens through the portals and turns at a corner whenever one of its sides crosses the other.
    turns.clear();
    math::Vec2 apex = from;
    math::Vec2 left = from;
    math::Vec2 right = from;
    std::size_t apexIndex = 0;
    std::size_t leftIndex = 0;
    std::size_t rightIndex = 0;

    // A side that never left the apex and the goal add no turn, and a corner the funnel wraps over several portals is one turn. A portal end that widens a side by less than the edge tolerance still tightens it, so the vertices along a straight wall never become turns.
    // clang-format off
    const auto addTurn = [&](std::size_t portal, bool onLeft) {
        if (portal == apexIndex || portal + 1 == portals.size()) {
            return;
        }

        const Clearance& current = portals[portal];
        const math::Vec2 corner = onLeft ? current.leftCorner : current.rightCorner;
        if (turns.empty() || turns.back().corner != corner) {
            turns.push_back({.corner = corner, .side = onLeft ? 1.0F : -1.0F, .radius = onLeft ? current.leftRadius : current.rightRadius});
        }
    };
    // clang-format on
    for (std::size_t index = 1; index < portals.size(); ++index) {
        const Clearance& portal = portals[index];
        if (area(apex, right, portal.right) <= NavGraph2D::kEdgeTolerance * math::Vec2::distance(apex, portal.right)) {
            if (apex == right || area(apex, left, portal.right) > 0.0F) {
                right = portal.right;
                rightIndex = index;
            } else {
                addTurn(leftIndex, true);
                apex = left;
                apexIndex = leftIndex;
                right = apex;
                rightIndex = apexIndex;
                index = apexIndex;
                continue;
            }
        }

        if (area(apex, left, portal.left) >= -NavGraph2D::kEdgeTolerance * math::Vec2::distance(apex, portal.left)) {
            if (apex == left || area(apex, right, portal.left) < 0.0F) {
                left = portal.left;
                leftIndex = index;
            } else {
                addTurn(rightIndex, false);
                apex = right;
                apexIndex = rightIndex;
                left = apex;
                leftIndex = apexIndex;
                index = apexIndex;
                continue;
            }
        }
    }

    bendAroundTurns(from, to, path);
}

void NavMeshQuery2D::bendAroundTurns(math::Vec2 start, math::Vec2 goal, NavMesh2D::Path& path) {
    // Consecutive turns share the line that touches both circles, on the side of the path each corner needs, and the first and last lines touch the start and the goal.
    directions.clear();
    math::Vec2 from = start;
    float fromOffset = 0.0F;
    for (const Turn& turn : turns) {
        directions.push_back(tangentDirection(from, turn.corner, turn.side * turn.radius - fromOffset));
        from = turn.corner;
        fromOffset = turn.side * turn.radius;
    }
    directions.push_back(tangentDirection(from, goal, -fromOffset));

    // Each turn becomes the corners of a polygon around its circle, whose sides touch the circle, one corner for turns up to a right angle and two for wider ones.
    addPoint(path, start);
    for (std::size_t index = 0; index < turns.size(); ++index) {
        const math::Vec2 in = directions[index];
        const math::Vec2 out = directions[index + 1];
        const float angle = std::atan2(math::Vec2::cross(in, out), math::Vec2::dot(in, out));
        const int count = std::fabs(angle) > std::numbers::pi_v<float> * 0.5F ? 2 : 1;
        const float slice = angle / static_cast<float>(count);
        const float reach = turns[index].side * turns[index].radius / std::cos(slice * 0.5F);
        for (int part = 0; part < count; ++part) {
            addPoint(path, turns[index].corner - in.rotated(slice * (static_cast<float>(part) + 0.5F)).getPerpendicular() * reach);
        }
    }
    addPoint(path, goal);
}

std::size_t NavMeshQuery2D::findPath(const NavGraph2D& graph, math::Vec2 start, math::Vec2 goal, const NavMesh2D::QueryOptions& options, NavMesh2D::Path& path) {
    path.points.clear();
    path.links.clear();
    path.status = NavMesh2D::Path::Status::Outside;
    path.length = 0.0F;

    const NavQueryFilter2D& filter = getFilter(options);
    const std::optional<NavGraph2D::Nearest> from = graph.findNearest(start, options.searchExtents, filter, found);
    const std::optional<NavGraph2D::Nearest> to = graph.findNearest(goal, options.searchExtents, filter, found);
    if (!from || !to) {
        return 0;
    }

    const std::optional<NavGraph2D::Nearest> fromRoom = findRoom(graph, *from, options.radius, filter);
    const std::optional<NavGraph2D::Nearest> toRoom = findRoom(graph, *to, options.radius, filter);
    if (!fromRoom || !toRoom) {
        return 0;
    }

    const Search result = search(graph, *fromRoom, *toRoom, options);

    // The corridor runs back from the last triangle along the edges that reached each one first.
    corridor.clear();
    for (std::uint32_t node = result.last; parentEdges[node] != kNoEdge; node = parents[node]) {
        corridor.push_back(parentEdges[node]);
    }
    std::ranges::reverse(corridor);

    bool partial = !result.reached;
    std::uint32_t last = result.last;
    if (corridor.size() + 1 > options.maxPolygons) {
        corridor.resize(options.maxPolygons - 1);
        last = corridor.empty() ? fromRoom->node : graph.getEdge(corridor.back()).to;
        partial = true;
    }

    math::Vec2 end = toRoom->point;
    if (partial) {
        const NavGraph2D::Nearest closest{.node = last, .point = graph.getClosestPoint(last, toRoom->point)};
        end = findRoom(graph, closest, options.radius, filter).value_or(closest).point;
    }

    // The path splits at every link, whose start it reaches and whose end it goes on from.
    addPoint(path, from->point);
    math::Vec2 stretch = fromRoom->point;
    std::size_t begin = 0;
    for (std::size_t step = 0; step < corridor.size(); ++step) {
        const NavGraph2D::Edge& edge = graph.getEdge(corridor[step]);
        if (edge.link == 0) {
            continue;
        }

        pullString(graph, stretch, edge.right, begin, step, options.radius, path);
        path.links.back() = edge.link;
        stretch = edge.left;
        begin = step + 1;
    }
    pullString(graph, stretch, end, begin, corridor.size(), options.radius, path);
    if (!partial) {
        addPoint(path, to->point);
    }

    if (path.points.size() > options.maxPoints) {
        path.points.resize(options.maxPoints);
        path.links.resize(options.maxPoints);
        partial = true;
    }

    path.status = partial ? NavMesh2D::Path::Status::Partial : NavMesh2D::Path::Status::Complete;
    for (std::size_t index = 1; index < path.points.size(); ++index) {
        path.length += math::Vec2::distance(path.points[index - 1], path.points[index]);
    }

    return result.visited;
}

std::optional<NavMesh2D::Location> NavMeshQuery2D::findNearest(const NavGraph2D& graph, math::Vec2 point, const NavMesh2D::QueryOptions& options) {
    const std::optional<NavGraph2D::Nearest> nearest = graph.findNearest(point, options.searchExtents, getFilter(options), found);
    if (!nearest) {
        return std::nullopt;
    }

    return locate(graph, nearest->node, nearest->point);
}

NavMeshQuery2D::Walk NavMeshQuery2D::walk(const NavGraph2D& graph, std::uint32_t node, math::Vec2 origin, math::Vec2 end, const NavQueryFilter2D& filter) {
    // The walk goes from triangle to triangle through the side it leaves by, and stops at a side that leads to no triangle the filter passes.
    const std::vector<NavGraph2D::Node>& nodes = graph.getNodes();
    const math::Vec2 direction = end - origin;
    float travelled = 0.0F;
    for (std::size_t step = 0; step <= nodes.size(); ++step) {
        if (graph.isInside(node, end)) {
            return {.node = node, .point = end, .wall = kNoSide};
        }

        const std::array<math::Vec2, 3>& corners = nodes[node].corners;
        float exit = std::numeric_limits<float>::infinity();
        std::uint8_t exitSide = kNoSide;
        for (std::uint8_t side = 0; side < 3; ++side) {
            const math::Vec2 a = corners[side];
            const math::Vec2 edge = corners[(side + 1U) % 3U] - a;
            const float approach = math::Vec2::cross(edge, direction);
            if (approach >= 0.0F) {
                continue;
            }

            const float t = math::Vec2::cross(edge, a - origin) / approach;
            if (t >= travelled - 1e-6F && t < exit) {
                exit = t;
                exitSide = side;
            }
        }
        if (exitSide == kNoSide || exit >= 1.0F) {
            return {.node = node, .point = end, .wall = kNoSide};
        }

        const math::Vec2 crossing = origin + direction * exit;
        std::uint32_t next = NavGraph2D::kNoNode;
        for (const NavGraph2D::Edge& edge : graph.getEdges(node)) {
            if (edge.link != 0 || edge.side != exitSide || filter.isExcluded(nodes[edge.to].area)) {
                continue;
            }

            const math::Vec2 span = edge.left - edge.right;
            const float along = math::Vec2::dot(crossing - edge.right, span) / std::max(span.getLengthSquared(), 1e-12F);
            const float slack = NavGraph2D::kEdgeTolerance / std::max(span.getLength(), NavGraph2D::kEdgeTolerance);
            if (along >= -slack && along <= 1.0F + slack) {
                next = edge.to;
                break;
            }
        }

        if (next == NavGraph2D::kNoNode) {
            return {.node = node, .point = crossing, .wall = exitSide};
        }

        node = next;
        travelled = exit;
    }

    return {.node = node, .point = origin + direction * travelled, .wall = kNoSide};
}

std::optional<NavRayHit2D> NavMeshQuery2D::raycast(const NavGraph2D& graph, math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options) {
    const NavQueryFilter2D& filter = getFilter(options);
    const std::optional<NavGraph2D::Nearest> from = graph.findNearest(start, options.searchExtents, filter, found);
    const float length = math::Vec2::distance(start, end);
    if (!from) {
        return NavRayHit2D{.hit = {.point = start, .normal = {}, .distance = 0.0F, .fraction = 0.0F, .index = 0}, .polygon = 0};
    }

    const Walk walked = walk(graph, from->node, from->point, end, filter);
    if (walked.wall == kNoSide) {
        return std::nullopt;
    }

    const std::array<math::Vec2, 3>& corners = graph.getNodes()[walked.node].corners;
    const math::Vec2 wall = corners[(walked.wall + 1U) % 3U] - corners[walked.wall];
    const float distance = math::Vec2::distance(start, walked.point);
    return NavRayHit2D{.hit = {.point = walked.point, .normal = wall.getNormalized().getPerpendicular(), .distance = distance, .fraction = length > 0.0F ? distance / length : 0.0F, .index = 0}, .polygon = graph.getReference(walked.node)};
}

void NavMeshQuery2D::flood(const NavGraph2D& graph, std::uint32_t start, math::Vec2 center, float radius, const NavQueryFilter2D& filter, std::size_t maxNodes) {
    beginSearch(graph);
    const std::vector<NavGraph2D::Node>& nodes = graph.getNodes();
    queue.assign(1, start);
    visits[start] = visit;
    for (std::size_t index = 0; index < queue.size() && queue.size() < maxNodes; ++index) {
        for (const NavGraph2D::Edge& edge : graph.getEdges(queue[index])) {
            if (edge.link != 0 || visits[edge.to] == visit || filter.isExcluded(nodes[edge.to].area)) {
                continue;
            }
            if (math::Vec2::distance(graph.getClosestPoint(edge.to, center), center) > radius) {
                continue;
            }

            visits[edge.to] = visit;
            queue.push_back(edge.to);
            if (queue.size() >= maxNodes) {
                break;
            }
        }
    }
}

std::optional<NavMesh2D::Location> NavMeshQuery2D::moveAlongSurface(const NavGraph2D& graph, math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options) {
    const NavQueryFilter2D& filter = getFilter(options);
    const std::optional<NavGraph2D::Nearest> from = graph.findNearest(start, options.searchExtents, filter, found);
    if (!from) {
        return std::nullopt;
    }

    // The move walks the triangles along its segment. The rest of a move that a wall stops slides along that wall from a hair inside it, as long as the slide still heads the way of the move.
    const math::Vec2 heading = end - from->point;
    math::Vec2 target = end;
    Walk walked = walk(graph, from->node, from->point, target, filter);
    for (std::size_t slide = 0; slide < kMaxSlides && walked.wall != kNoSide; ++slide) {
        const std::array<math::Vec2, 3>& corners = graph.getNodes()[walked.node].corners;
        const math::Vec2 along = (corners[(walked.wall + 1U) % 3U] - corners[walked.wall]).getNormalized();
        const math::Vec2 inside = walked.point + along.getPerpendicular() * kSlideInset;
        const math::Vec2 slid = along * math::Vec2::dot(target - inside, along);
        if (math::Vec2::dot(slid, heading) <= 0.0F) {
            break;
        }

        target = inside + slid;
        walked = walk(graph, walked.node, inside, target, filter);
    }

    return locate(graph, walked.node, walked.point);
}

std::optional<NavMesh2D::WallHit> NavMeshQuery2D::findDistanceToWall(const NavGraph2D& graph, math::Vec2 point, float radius, const NavMesh2D::QueryOptions& options) {
    const NavQueryFilter2D& filter = getFilter(options);
    const std::optional<NavGraph2D::Nearest> from = graph.findNearest(point, options.searchExtents, filter, found);
    if (!from) {
        return std::nullopt;
    }

    // The walls of the mesh and the edges toward triangles that the filter excludes both stop an agent.
    std::optional<NavMesh2D::WallHit> closest;
    // clang-format off
    const auto consider = [&](const math::Segment2D& wall) {
        const math::Vec2 position = math::Geometry2D::closestPoint(wall, from->point);
        const float distance = math::Vec2::distance(position, from->point);
        if (distance < radius && (!closest || distance < closest->distance)) {
            const math::Vec2 away = from->point - position;
            closest = NavMesh2D::WallHit{.distance = distance, .position = position, .normal = away.isZero() ? (wall.end - wall.start).getNormalized().getPerpendicular() : away / distance};
        }
    };
    // clang-format on

    graph.collectWalls(math::Rect2D::fromCenter(from->point, math::Vec2{radius, radius} * 2.0F), found);
    for (const std::uint32_t wall : found) {
        consider(graph.getWalls()[wall]);
    }

    flood(graph, from->node, from->point, radius, filter, options.maxNodes);
    const std::vector<NavGraph2D::Node>& nodes = graph.getNodes();
    for (const std::uint32_t node : queue) {
        for (const NavGraph2D::Edge& edge : graph.getEdges(node)) {
            if (edge.link == 0 && filter.isExcluded(nodes[edge.to].area)) {
                consider({edge.right, edge.left});
            }
        }
    }

    return closest;
}

std::optional<NavMesh2D::Location> NavMeshQuery2D::findRandomPoint(const NavGraph2D& graph, math::Random& random, const NavMesh2D::QueryOptions& options) const {
    // Each triangle wins the draw with the share of its area among the triangles seen so far, so every unit of area is as likely as any other.
    const NavQueryFilter2D& filter = getFilter(options);
    const std::vector<NavGraph2D::Node>& nodes = graph.getNodes();
    std::uint32_t chosen = NavGraph2D::kNoNode;
    float total = 0.0F;
    for (std::uint32_t node = 0; node < nodes.size(); ++node) {
        if (filter.isExcluded(nodes[node].area)) {
            continue;
        }

        const float size = graph.getArea(node);
        total += size;
        if (size > 0.0F && random.nextFloat() * total < size) {
            chosen = node;
        }
    }
    if (chosen == NavGraph2D::kNoNode) {
        return std::nullopt;
    }

    const std::array<math::Vec2, 3>& corners = nodes[chosen].corners;
    const float spread = std::sqrt(random.nextFloat());
    const float share = random.nextFloat();
    const math::Vec2 point = corners[0] * (1.0F - spread) + corners[1] * (spread * (1.0F - share)) + corners[2] * (spread * share);
    return locate(graph, chosen, point);
}

std::optional<NavMesh2D::Location> NavMeshQuery2D::findRandomPointAround(const NavGraph2D& graph, math::Vec2 center, float radius, math::Random& random, const NavMesh2D::QueryOptions& options) {
    const NavQueryFilter2D& filter = getFilter(options);
    const std::optional<NavGraph2D::Nearest> from = graph.findNearest(center, options.searchExtents, filter, found);
    if (!from) {
        return std::nullopt;
    }

    flood(graph, from->node, from->point, radius, filter, options.maxNodes);
    weights.clear();
    float total = 0.0F;
    for (const std::uint32_t node : queue) {
        total += graph.getArea(node);
        weights.push_back(total);
    }

    // A point drawn by area from the triangles that reach the circle counts when it lies inside the circle, and after the last try the center itself answers.
    const std::vector<NavGraph2D::Node>& nodes = graph.getNodes();
    for (std::size_t attempt = 0; attempt < kRandomTries && total > 0.0F; ++attempt) {
        const auto pick = static_cast<std::size_t>(std::ranges::upper_bound(weights, random.nextFloat() * total) - weights.begin());
        const std::uint32_t node = queue[std::min(pick, queue.size() - 1)];
        const std::array<math::Vec2, 3>& corners = nodes[node].corners;
        const float spread = std::sqrt(random.nextFloat());
        const float share = random.nextFloat();
        const math::Vec2 point = corners[0] * (1.0F - spread) + corners[1] * (spread * (1.0F - share)) + corners[2] * (spread * share);
        if (math::Vec2::distance(point, from->point) <= radius) {
            return locate(graph, node, point);
        }
    }

    return locate(graph, from->node, from->point);
}

} // namespace haylen::navigation2d::delaunay
