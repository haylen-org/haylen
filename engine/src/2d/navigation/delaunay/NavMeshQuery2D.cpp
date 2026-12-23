#include "2d/navigation/delaunay/NavMeshQuery2D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>

#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::navigation2d::delaunay {

const NavQueryFilter2D NavMeshQuery2D::kDefaultFilter{};

const NavQueryFilter2D& NavMeshQuery2D::getFilter(const NavMesh2D::QueryOptions& options) noexcept {
    return options.filter != nullptr ? *options.filter : kDefaultFilter;
}

bool NavMeshQuery2D::isWorse(const OpenState& lhs, const OpenState& rhs) noexcept {
    return lhs.estimate != rhs.estimate ? lhs.estimate > rhs.estimate : lhs.state > rhs.state;
}

NavMesh2D::Location NavMeshQuery2D::locate(const NavGraph2D& graph, std::uint32_t node, math::Vec2 point) const {
    return {.position = point, .polygon = graph.getReference(node), .area = graph.getNodes()[node].area};
}

void NavMeshQuery2D::beginSearch(const NavGraph2D& graph) {
    const std::size_t count = graph.getNodes().size();
    if (visits.size() < count) {
        visits.resize(count, 0);
        cells.resize(count);
    }

    // Each search stamps the triangles it meets with `visit`.
    if (++visit == 0) {
        std::ranges::fill(visits, 0U);
        visit = 1;
    }
}

void NavMeshQuery2D::collectNearWalls(const NavGraph2D& graph, const math::Rect2D& reach) {
    graph.collectWalls(reach, found);
    nearWalls.clear();
    for (const std::uint32_t wall : found) {
        nearWalls.push_back(graph.getWalls()[wall]);
    }
}

bool NavMeshQuery2D::hasRoom(math::Vec2 spot, float radius) const noexcept {
    return std::ranges::none_of(nearWalls, [&](const math::Segment2D& wall) { return math::Geometry2D::distanceToSegment(wall, spot) < radius - NavGraph2D::kEdgeTolerance; });
}

bool NavMeshQuery2D::hasRoom(const math::Segment2D& part, math::Vec2 start, float radius) const noexcept {
    // clang-format off
    return std::ranges::none_of(nearWalls, [&](const math::Segment2D& wall) {
        // A way on the mesh crosses no wall, so an end of the part or of the wall is where they come closest.
        const float fromPart = std::min(math::Geometry2D::distanceToSegment(wall, part.start), math::Geometry2D::distanceToSegment(wall, part.end));
        const float fromWall = std::min(math::Geometry2D::distanceToSegment(part, wall.start), math::Geometry2D::distanceToSegment(part, wall.end));
        const float room = std::min(radius, math::Geometry2D::distanceToSegment(wall, start));
        return std::min(fromPart, fromWall) < room - NavGraph2D::kEdgeTolerance;
    });
    // clang-format on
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

void NavMeshQuery2D::collectSpots(math::Vec2 point, float radius) {
    // Every spot the radius away from the walls lies on the walls moved by the radius to their walkable side or on the circles of the radius around their ends. The closest one is the foot of the point on one of those pieces or a point where two of them cross.
    offsets.clear();
    spots.clear();
    for (const math::Segment2D& wall : nearWalls) {
        const math::Vec2 normal = (wall.end - wall.start).getNormalized().getPerpendicular() * radius;
        offsets.push_back({wall.start + normal, wall.end + normal});
    }

    for (std::size_t index = 0; index < offsets.size(); ++index) {
        const math::Vec2 corner = nearWalls[index].start;
        spots.push_back(math::Geometry2D::closestPoint(offsets[index], point));

        // A point right on the corner lies the radius away from every spot of the circle around it, and the feet on the moved walls are such spots already.
        if (point != corner) {
            spots.push_back(corner + (point - corner).getNormalized() * radius);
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
}

std::optional<NavGraph2D::Nearest> NavMeshQuery2D::findRoom(const NavGraph2D& graph, const NavGraph2D::Nearest& point, float radius, const NavQueryFilter2D& filter) {
    if (radius <= 0.0F) {
        return point;
    }

    const float reach = radius * 2.0F;
    collectNearWalls(graph, math::Rect2D::fromCenter(point.point, math::Vec2{reach + radius, reach + radius} * 2.0F));
    if (hasRoom(point.point, radius)) {
        return point;
    }

    collectSpots(point.point, radius);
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

void NavMeshQuery2D::buildCell(const NavGraph2D& graph, std::uint32_t node, float radius) {
    const std::array<math::Vec2, 3>& corners = graph.getNodes()[node].corners;
    collectNearWalls(graph, math::Geometry2D::bounds(corners).expanded(radius));
    cell.build(corners, nearWalls, radius - NavGraph2D::kEdgeTolerance);
}

std::uint32_t NavMeshQuery2D::placeState(std::uint32_t node, math::Vec2 point) {
    const std::uint32_t region = locator.find(cell, point);
    if (region != ClearCell2D::kNoRegion) {
        return cells[node].firstState + region;
    }

    // Two places of one triangle that no opening leads to may lie on both sides of a gap that is too narrow for the agent.
    for (const std::uint32_t pocket : pockets) {
        if (states[pocket].node == node && locator.isTogether(cell, states[pocket].entry, point)) {
            return pocket;
        }
    }

    pockets.push_back(static_cast<std::uint32_t>(states.size()));
    states.push_back({.node = node, .region = region, .score = std::numeric_limits<float>::infinity(), .entry = point, .parent = kNoState, .edge = kNoEdge, .settled = false});
    return pockets.back();
}

void NavMeshQuery2D::openCell(const NavGraph2D& graph, std::uint32_t node, float radius) {
    if (visits[node] == visit) {
        return;
    }

    // Without a radius, or with no wall within it, every edge of the triangle is open from end to end.
    visits[node] = visit;
    if (radius > 0.0F) {
        buildCell(graph, node, radius);
    }
    const bool blocked = radius > 0.0F && cell.isBlocked();
    const std::uint32_t regionCount = blocked ? cell.getRegionCount() : 1U;
    Cell& opened = cells[node];
    opened = {.firstState = static_cast<std::uint32_t>(states.size()), .firstGate = static_cast<std::uint32_t>(gates.size()), .gateCount = 0};
    for (std::uint32_t region = 0; region < regionCount; ++region) {
        states.push_back({.node = node, .region = region, .score = std::numeric_limits<float>::infinity(), .entry = {}, .parent = kNoState, .edge = kNoEdge, .settled = false});
    }

    const std::array<math::Vec2, 3>& corners = graph.getNodes()[node].corners;
    const std::uint32_t firstEdge = graph.getEdgeIndex(node);
    const std::span<const NavGraph2D::Edge> edges = graph.getEdges(node);
    for (std::size_t index = 0; index < edges.size(); ++index) {
        const NavGraph2D::Edge& edge = edges[index];
        const std::uint32_t edgeIndex = firstEdge + static_cast<std::uint32_t>(index);
        if (!blocked || edge.link != 0) {
            gates.push_back({.edge = edgeIndex, .state = blocked ? placeState(node, edge.right) : opened.firstState, .right = edge.right, .left = edge.left});
            continue;
        }

        // An edge toward another tile takes only a part of its side, so each opening of the side counts as far as it lies on the edge.
        const math::Vec2 start = corners[edge.side];
        const math::Vec2 along = corners[(edge.side + 1U) % 3U] - start;
        const float squared = along.getLengthSquared();
        const float low = math::Vec2::dot(edge.right - start, along) / squared;
        const float high = math::Vec2::dot(edge.left - start, along) / squared;
        for (const ClearCell2D::Opening& opening : cell.getOpenings()) {
            const float from = std::max(low, opening.low);
            const float to = std::min(high, opening.high);
            if (opening.side == edge.side && (to - from) * std::sqrt(squared) > NavGraph2D::kEdgeTolerance) {
                gates.push_back({.edge = edgeIndex, .state = opened.firstState + opening.region, .right = start + along * from, .left = start + along * to});
            }
        }
    }
    opened.gateCount = static_cast<std::uint32_t>(gates.size()) - opened.firstGate;
}

std::uint32_t NavMeshQuery2D::findState(const NavGraph2D& graph, std::uint32_t node, math::Vec2 point, float radius) {
    openCell(graph, node, radius);
    if (radius <= 0.0F) {
        return cells[node].firstState;
    }

    buildCell(graph, node, radius);
    return placeState(node, point);
}

std::uint32_t NavMeshQuery2D::crossGate(const NavGraph2D& graph, const Gate& gate, std::uint32_t from, float radius) {
    // Both triangles see the same walls along their edge, so the gate has the same place in both.
    const std::uint32_t node = graph.getEdge(gate.edge).to;
    openCell(graph, node, radius);
    const Cell& entered = cells[node];
    if (radius <= 0.0F) {
        return entered.firstState;
    }

    const math::Vec2 middle = (gate.right + gate.left) * 0.5F;
    std::uint32_t state = kNoState;
    float closest = math::Vec2::distance(gate.right, gate.left);
    for (const Gate& other : std::span<const Gate>(gates).subspan(entered.firstGate, entered.gateCount)) {
        const NavGraph2D::Edge& edge = graph.getEdge(other.edge);
        const float distance = math::Vec2::distance((other.right + other.left) * 0.5F, middle);
        if (edge.link == 0 && edge.to == from && distance < closest) {
            closest = distance;
            state = other.state;
        }
    }

    return state;
}

void NavMeshQuery2D::reach(std::uint32_t state, std::uint32_t parent, std::uint32_t edge, math::Vec2 entry, float score, math::Vec2 goal) {
    State& reached = states[state];
    if (reached.settled || score >= reached.score) {
        return;
    }

    reached.score = score;
    reached.entry = entry;
    reached.parent = parent;
    reached.edge = edge;
    open.push_back({.estimate = score + math::Vec2::distance(entry, goal), .state = state});
    std::ranges::push_heap(open, &NavMeshQuery2D::isWorse);
}

void NavMeshQuery2D::expand(const NavGraph2D& graph, std::uint32_t current, math::Vec2 goal, const NavMesh2D::QueryOptions& options) {
    // The states and the gates grow while the search opens triangles, so nothing here keeps a reference to one.
    const NavQueryFilter2D& filter = getFilter(options);
    const std::vector<NavGraph2D::Node>& nodes = graph.getNodes();
    const State from = states[current];
    const Cell opened = cells[from.node];
    const float cost = filter.getCost(nodes[from.node].area);
    for (std::uint32_t index = 0; index < opened.gateCount; ++index) {
        const Gate gate = gates[opened.firstGate + index];
        const NavGraph2D::Edge& edge = graph.getEdge(gate.edge);
        if (gate.state != current || filter.isExcluded(nodes[edge.to].area) || (edge.link != 0 && filter.isExcluded(edge.area))) {
            continue;
        }

        // Corridors enter each triangle through the middle of the clear part of the shared edge, which keeps the search cheap and close to the true length, and a link costs its length in its own area.
        if (edge.link != 0) {
            const float score = from.score + math::Vec2::distance(from.entry, edge.right) * cost + math::Vec2::distance(edge.right, edge.left) * filter.getCost(edge.area);
            reach(findState(graph, edge.to, edge.left, options.radius), current, gate.edge, edge.left, score, goal);
            continue;
        }

        const std::uint32_t state = crossGate(graph, gate, from.node, options.radius);
        if (state != kNoState) {
            const math::Vec2 entry = (gate.right + gate.left) * 0.5F;
            reach(state, current, gate.edge, entry, from.score + math::Vec2::distance(from.entry, entry) * cost, goal);
        }
    }
}

math::Vec2 NavMeshQuery2D::findEnd(const NavGraph2D& graph, std::uint32_t state, math::Vec2 goal, float radius) {
    const State& last = states[state];
    if (radius <= 0.0F) {
        return graph.getClosestPoint(last.node, goal);
    }

    buildCell(graph, last.node, radius);
    if (!cell.isBlocked()) {
        return graph.getClosestPoint(last.node, goal);
    }

    // A spot belongs to the state when it lies in its region or, for a place without an opening, where the agent gets to without leaving the triangle.
    // clang-format off
    const auto holds = [&](math::Vec2 spot) {
        return locator.find(cell, spot) == last.region && (last.region != ClearCell2D::kNoRegion || locator.isTogether(cell, last.entry, spot));
    };
    // clang-format on

    // The closest place with room is a spot inside the region, the closest point of one of its openings or, where neither is closer, the point the search came in by.
    math::Vec2 end = last.entry;
    float closest = math::Vec2::distance(end, goal);
    for (const ClearCell2D::Opening& opening : cell.getOpenings()) {
        const math::Vec2 point = math::Geometry2D::closestPoint({cell.getPoint(opening.side, opening.low), cell.getPoint(opening.side, opening.high)}, goal);
        if (opening.region == last.region && math::Vec2::distance(point, goal) < closest) {
            closest = math::Vec2::distance(point, goal);
            end = point;
        }
    }

    collectSpots(goal, radius);
    for (const math::Vec2 spot : spots) {
        const float distance = math::Vec2::distance(spot, goal);
        if (distance < closest && graph.isInside(last.node, spot) && hasRoom(spot, radius) && holds(spot)) {
            closest = distance;
            end = spot;
        }
    }

    return end;
}

void NavMeshQuery2D::endNearGoal(const NavGraph2D& graph, math::Vec2 goal, float radius, Search& result) {
    // No point of a state is closer than its triangle, so the states in the order of their triangles end the look once none that follows can win.
    ends.clear();
    for (std::uint32_t state = 0; state < states.size(); ++state) {
        if (states[state].settled) {
            ends.push_back({.estimate = math::Vec2::distance(graph.getClosestPoint(states[state].node, goal), goal), .state = state});
        }
    }
    std::ranges::sort(ends, [](const OpenState& lhs, const OpenState& rhs) { return isWorse(rhs, lhs); });

    float closest = std::numeric_limits<float>::infinity();
    for (const OpenState& candidate : ends) {
        if (candidate.estimate >= closest) {
            return;
        }

        const math::Vec2 end = findEnd(graph, candidate.state, goal, radius);
        const float distance = math::Vec2::distance(end, goal);
        if (distance < closest) {
            closest = distance;
            result.last = candidate.state;
            result.end = end;
        }
    }
}

NavMeshQuery2D::Search NavMeshQuery2D::search(const NavGraph2D& graph, const NavGraph2D::Nearest& from, const NavGraph2D::Nearest& to, const NavMesh2D::QueryOptions& options) {
    beginSearch(graph);
    states.clear();
    pockets.clear();
    gates.clear();
    open.clear();
    const std::uint32_t goal = findState(graph, to.node, to.point, options.radius);
    const std::uint32_t start = findState(graph, from.node, from.point, options.radius);
    reach(start, kNoState, kNoEdge, from.point, 0.0F, to.point);

    Search result{.last = start, .end = from.point, .reached = false, .visited = 0};
    while (!open.empty() && result.visited < options.maxNodes) {
        std::ranges::pop_heap(open, &NavMeshQuery2D::isWorse);
        const std::uint32_t current = open.back().state;
        open.pop_back();
        if (states[current].settled) {
            continue;
        }

        states[current].settled = true;
        ++result.visited;
        if (current == goal) {
            result.last = current;
            result.end = to.point;
            result.reached = true;
            return result;
        }

        expand(graph, current, to.point, options);
    }

    endNearGoal(graph, to.point, options.radius, result);
    return result;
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

    // The corridor runs back from the last state along the edges that reached each one first.
    corridor.clear();
    std::uint32_t last = result.last;
    for (std::uint32_t state = last; states[state].parent != kNoState; state = states[state].parent) {
        corridor.push_back(states[state].edge);
    }
    std::ranges::reverse(corridor);

    bool partial = !result.reached;
    math::Vec2 end = result.end;
    if (corridor.size() + 1 > options.maxPolygons) {
        for (std::size_t step = corridor.size() + 1; step > options.maxPolygons; --step) {
            last = states[last].parent;
        }

        corridor.resize(options.maxPolygons - 1);
        end = findEnd(graph, last, toRoom->point, options.radius);
        partial = true;
    }

    // The path splits at every link, whose start it reaches and whose end it goes on from.
    TautPath2D::addPoint(path, from->point);
    math::Vec2 stretch = fromRoom->point;
    std::size_t begin = 0;
    for (std::size_t step = 0; step < corridor.size(); ++step) {
        const NavGraph2D::Edge& edge = graph.getEdge(corridor[step]);
        if (edge.link == 0) {
            continue;
        }

        taut.pull(graph, filter, std::span<const std::uint32_t>(corridor).subspan(begin, step - begin), stretch, edge.right, options.radius, path);
        path.links.back() = edge.link;
        stretch = edge.left;
        begin = step + 1;
    }
    taut.pull(graph, filter, std::span<const std::uint32_t>(corridor).subspan(begin), stretch, end, options.radius, path);
    if (!partial) {
        TautPath2D::addPoint(path, to->point);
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

bool NavMeshQuery2D::isWayClear(const NavGraph2D& graph, math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options) {
    if (raycast(graph, start, end, options)) {
        return false;
    }

    math::Segment2D part{start, start};
    for (std::size_t index = 1; index <= kWayParts; ++index) {
        part = {part.end, math::Vec2::lerp(start, end, static_cast<float>(index) / static_cast<float>(kWayParts))};
        collectNearWalls(graph, math::Rect2D::fromMinMax(math::Vec2::min(part.start, part.end), math::Vec2::max(part.start, part.end)).expanded(options.radius));
        if (!hasRoom(part, start, options.radius)) {
            return false;
        }
    }

    return true;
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
