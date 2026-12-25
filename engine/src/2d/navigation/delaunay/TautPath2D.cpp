#include "2d/navigation/delaunay/TautPath2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::navigation2d::delaunay {

float TautPath2D::area(math::Vec2 a, math::Vec2 b, math::Vec2 c) noexcept {
    return math::Vec2::cross(c - a, b - a);
}

bool TautPath2D::isSame(math::Vec2 lhs, math::Vec2 rhs) noexcept {
    return math::Vec2::distance(lhs, rhs) <= NavGraph2D::kEdgeTolerance;
}

void TautPath2D::addPoint(NavMesh2D::Path& path, math::Vec2 point) {
    if (path.points.empty() || path.points.back() != point) {
        path.points.push_back(point);
        path.links.push_back(0);
    }
}

// A turn on the point the line starts from, which an agent without a radius standing on a corner makes, has no line, and its corner lies on that point whatever the direction, so it takes none.
math::Vec2 TautPath2D::tangentDirection(math::Vec2 from, math::Vec2 to, float offset) {
    const math::Vec2 toward = to - from;
    if (toward.isZero()) {
        return {};
    }

    const float distance = toward.getLength();
    const float sine = distance > std::fabs(offset) ? offset / distance : std::copysign(1.0F, offset);
    return toward.getNormalized().rotated(-math::Math::asin(sine));
}

float TautPath2D::findBlockedSide(const Barrier& barrier, math::Vec2 end, math::Vec2 direction) noexcept {
    const math::Vec2 other = isSame(barrier.side.start, end) ? barrier.side.end : barrier.side.start;
    const float offset = math::Vec2::cross(direction, other - end);
    if (std::fabs(offset) > NavGraph2D::kEdgeTolerance) {
        return offset > 0.0F ? 1.0F : -1.0F;
    }

    return math::Vec2::dot(direction, barrier.side.end - barrier.side.start) > 0.0F ? -1.0F : 1.0F;
}

void TautPath2D::collectBarriers(const NavGraph2D& graph, const NavQueryFilter2D& filter, const math::Rect2D& reach) {
    barriers.clear();
    graph.collectWalls(reach, found);
    for (const std::uint32_t wall : found) {
        barriers.push_back({.side = graph.getWalls()[wall], .wall = true});
    }

    // An area that costs more or that the filter excludes holds the string like a wall, or the string would cut through it.
    graph.collectAreaBorders(reach, found);
    for (const std::uint32_t index : found) {
        const NavGraph2D::AreaBorder& border = graph.getAreaBorders()[index];
        const float left = filter.isExcluded(border.left) ? std::numeric_limits<float>::infinity() : filter.getCost(border.left);
        const float right = filter.isExcluded(border.right) ? std::numeric_limits<float>::infinity() : filter.getCost(border.right);
        if (left < right) {
            barriers.push_back({.side = border.side, .wall = false});
        } else if (right < left) {
            barriers.push_back({.side = {border.side.end, border.side.start}, .wall = false});
        }
    }
}

void TautPath2D::runFunnel() {
    // A funnel from the apex tightens through the portals and turns at a corner whenever one of its sides crosses the other.
    string.assign(1, {.point = portals.front().left, .side = 0.0F});
    math::Vec2 apex = portals.front().left;
    math::Vec2 left = apex;
    math::Vec2 right = apex;
    std::size_t apexIndex = 0;
    std::size_t leftIndex = 0;
    std::size_t rightIndex = 0;

    // A side that never left the apex and the goal add no corner, and a corner the funnel wraps over several portals is one corner.
    // clang-format off
    const auto addCorner = [&](std::size_t portal, bool onLeft) {
        if (portal == apexIndex || portal + 1 == portals.size()) {
            return;
        }

        const math::Vec2 corner = onLeft ? portals[portal].left : portals[portal].right;
        if (string.back().point != corner) {
            string.push_back({.point = corner, .side = onLeft ? 1.0F : -1.0F});
        }
    };
    // clang-format on
    for (std::size_t index = 1; index < portals.size(); ++index) {
        const Portal& portal = portals[index];
        if (area(apex, right, portal.right) <= NavGraph2D::kEdgeTolerance * math::Vec2::distance(apex, portal.right)) {
            if (apex == right || area(apex, left, portal.right) > 0.0F) {
                right = portal.right;
                rightIndex = index;
            } else {
                addCorner(leftIndex, true);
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
                addCorner(rightIndex, false);
                apex = right;
                apexIndex = rightIndex;
                left = apex;
                leftIndex = apexIndex;
                index = apexIndex;
                continue;
            }
        }
    }

    string.push_back({.point = portals.back().left, .side = 0.0F});
}

bool TautPath2D::holdsString(math::Vec2 end, const Barrier& barrier, math::Vec2 previous, math::Vec2 corner, math::Vec2 next, float side) const noexcept {
    if (isSame(end, previous) || isSame(end, corner) || isSame(end, next)) {
        return false;
    }

    // The string moves from the two legs of the corner toward the line between their far ends, so only the ends between them hold it.
    const math::Vec2 base = (next - previous).getNormalized();
    if (math::Vec2::cross(base, end - previous) * side > -NavGraph2D::kEdgeTolerance) {
        return false;
    }

    const math::Vec2 in = (corner - previous).getNormalized();
    const math::Vec2 out = (next - corner).getNormalized();
    const float inOffset = math::Vec2::cross(in, end - previous) * side;
    const float outOffset = math::Vec2::cross(out, end - corner) * side;
    if (inOffset < -NavGraph2D::kEdgeTolerance || outOffset < -NavGraph2D::kEdgeTolerance) {
        return false;
    }

    // A barrier that ends on a leg holds the string only from the side the string moves to.
    if (inOffset <= NavGraph2D::kEdgeTolerance) {
        return findBlockedSide(barrier, end, in) == side;
    }

    return outOffset > NavGraph2D::kEdgeTolerance || findBlockedSide(barrier, end, out) == side;
}

void TautPath2D::wrap(math::Vec2 previous, math::Vec2 corner, math::Vec2 next, float side) {
    held.clear();
    for (const Barrier& barrier : barriers) {
        for (const math::Vec2 end : {barrier.side.start, barrier.side.end}) {
            if (holdsString(end, barrier, previous, corner, next, side)) {
                held.push_back(end);
            }
        }
    }

    // The string rests on the convex hull of the ends that hold it, which a walk from end to end along its outside finds.
    wrapped.clear();
    math::Vec2 current = previous;
    while (true) {
        math::Vec2 best = next;
        std::size_t chosen = held.size();
        for (std::size_t index = 0; index < held.size(); ++index) {
            const float turn = math::Vec2::cross(best - current, held[index] - current) * side;
            if (turn < 0.0F || (turn == 0.0F && math::Vec2::distanceSquared(current, held[index]) > math::Vec2::distanceSquared(current, best))) {
                best = held[index];
                chosen = index;
            }
        }
        if (chosen == held.size()) {
            return;
        }

        held.erase(held.begin() + static_cast<std::ptrdiff_t>(chosen));
        if (!isSame(best, current)) {
            wrapped.push_back({.point = best, .side = side});
            current = best;
        }
    }
}

bool TautPath2D::isShorter(math::Vec2 previous, math::Vec2 corner, math::Vec2 next) const noexcept {
    // The gain is compared in doubles, whose rounding stays far below the share of the way that counts as shorter.
    // clang-format off
    const auto measure = [](math::Vec2 from, math::Vec2 to) {
        const double x = static_cast<double>(to.x) - static_cast<double>(from.x);
        const double y = static_cast<double>(to.y) - static_cast<double>(from.y);
        return std::sqrt(x * x + y * y);
    };
    // clang-format on
    double around = 0.0;
    math::Vec2 last = previous;
    for (const Corner& entry : wrapped) {
        around += measure(last, entry.point);
        last = entry.point;
    }
    around += measure(last, next);

    return around < (measure(previous, corner) + measure(corner, next)) * (1.0 - kShorterShare);
}

void TautPath2D::tighten(const NavGraph2D& graph, const NavQueryFilter2D& filter) {
    std::size_t index = 1;
    while (index + 1 < string.size()) {
        const math::Vec2 previous = string[index - 1].point;
        const Corner corner = string[index];
        const math::Vec2 next = string[index + 1].point;
        const std::array<math::Vec2, 3> triangle{previous, corner.point, next};
        const bool straight = math::Geometry2D::distanceToSegment({previous, next}, corner.point) <= NavGraph2D::kEdgeTolerance;
        wrapped.clear();
        if (!straight) {
            collectBarriers(graph, filter, math::Geometry2D::bounds(triangle).expanded(NavGraph2D::kEdgeTolerance));

            // A corner stays while the string turns around it and it is the end of a barrier.
            const float side = math::Vec2::cross(corner.point - previous, next - corner.point) > 0.0F ? 1.0F : -1.0F;
            const bool anchored = std::ranges::any_of(barriers, [&](const Barrier& barrier) { return isSame(barrier.side.start, corner.point) || isSame(barrier.side.end, corner.point); });
            if (anchored && side == corner.side) {
                ++index;
                continue;
            }

            // Corners take the place of one only on a shorter way, so no step undoes another and the string settles.
            wrap(previous, corner.point, next, side);
            if (!wrapped.empty() && !isShorter(previous, corner.point, next)) {
                ++index;
                continue;
            }
        }

        // The corner before the change may hold nothing any more either.
        const auto place = string.erase(string.begin() + static_cast<std::ptrdiff_t>(index));
        string.insert(place, wrapped.begin(), wrapped.end());
        index = std::max<std::size_t>(index - 1, 1);
    }
}

float TautPath2D::getRoom(math::Vec2 corner, float radius) const noexcept {
    // An end of the way without room for the radius, such as the end of a link next to a wall, brings the path as close to the wall as it lies itself.
    return std::min({radius, math::Vec2::distance(corner, string.front().point), math::Vec2::distance(corner, string.back().point)});
}

TautPath2D::Leg TautPath2D::getLeg(std::size_t first, std::size_t last) const {
    const Turn from = first > 0 ? turns[first - 1] : Turn{.corner = string.front().point, .side = 0.0F, .radius = 0.0F, .place = 0.0F};
    const Turn to = last < turns.size() ? turns[last] : Turn{.corner = string.back().point, .side = 0.0F, .radius = 0.0F, .place = static_cast<float>(string.size() - 1)};

    // Consecutive turns share the line that touches both circles, on the side of the path each corner needs, and the first and last lines touch the ends of the way.
    const float fromOffset = from.side * from.radius;
    const float toOffset = to.side * to.radius;
    const math::Vec2 direction = tangentDirection(from.corner, to.corner, toOffset - fromOffset);
    const math::Vec2 across = direction.getPerpendicular();
    return {.start = from.corner - across * fromOffset, .end = to.corner - across * toOffset, .direction = direction, .startPlace = from.place, .endPlace = to.place};
}

float TautPath2D::getGap(const Leg& leg, math::Vec2 corner, float side, float room) noexcept {
    return side * math::Vec2::cross(leg.direction, corner - leg.start) - room;
}

bool TautPath2D::isIdle(std::size_t index) const {
    if (turns[index].kept || math::Vec2::dot(getLeg(index, index).direction, getLeg(index + 1, index + 1).direction) <= 0.0F) {
        return false;
    }

    return getGap(getLeg(index, index + 1), turns[index].corner, turns[index].side, turns[index].radius) >= -NavGraph2D::kEdgeTolerance;
}

TautPath2D::Placement TautPath2D::placeOnString(math::Vec2 point, const Barrier& barrier, const Leg& leg) const noexcept {
    const auto first = std::min(static_cast<std::size_t>(leg.startPlace), string.size() - 2);
    std::size_t closest = first;
    float closestShare = 0.0F;
    float closestDistance = std::numeric_limits<float>::infinity();
    for (std::size_t index = first; index + 1 < string.size() && static_cast<float>(index) < std::max(leg.endPlace, leg.startPlace + kStraight); ++index) {
        const math::Vec2 start = string[index].point;
        const math::Vec2 along = string[index + 1].point - start;
        const float low = std::clamp(leg.startPlace - static_cast<float>(index), 0.0F, 1.0F);
        const float high = std::clamp(leg.endPlace - static_cast<float>(index), low, 1.0F);
        const float squared = along.getLengthSquared();
        const float share = std::clamp(squared > 0.0F ? math::Vec2::dot(point - start, along) / squared : 0.0F, low, high);
        const float distance = math::Vec2::distance(start + along * share, point);
        if (distance < closestDistance) {
            closestDistance = distance;
            closest = index;
            closestShare = share;
        }
    }

    // A point closest to a corner of the string lies on the outside of its bend, unless it is the corner.
    const float place = static_cast<float>(closest) + closestShare;
    if (closestShare >= 1.0F && closest + 2 < string.size() && place < leg.endPlace) {
        const float side = string[closest + 1].side;
        return {.side = closestDistance <= NavGraph2D::kEdgeTolerance ? side : -side, .place = place};
    }

    const math::Vec2 direction = (string[closest + 1].point - string[closest].point).getNormalized();
    const float offset = math::Vec2::cross(direction, point - string[closest].point);
    if (std::fabs(offset) <= NavGraph2D::kEdgeTolerance) {
        return {.side = findBlockedSide(barrier, point, direction), .place = place};
    }

    return {.side = offset > 0.0F ? 1.0F : -1.0F, .place = place};
}

std::optional<TautPath2D::Turn> TautPath2D::findTurn(const NavGraph2D& graph, const NavQueryFilter2D& filter, const Leg& leg, float radius) {
    // The end of a wall deepest inside the band of the radius around the leg is a corner the path turns around too. The string passes every wall on its right side, so an end that the leg left on the wrong side is deeper than any other.
    const float length = math::Vec2::distance(leg.start, leg.end);
    collectBarriers(graph, filter, math::Rect2D::fromMinMax(math::Vec2::min(leg.start, leg.end), math::Vec2::max(leg.start, leg.end)).expanded(radius * 2.0F));
    std::optional<Turn> deepest;
    float deepestGap = -NavGraph2D::kEdgeTolerance;
    for (const Barrier& barrier : barriers) {
        if (!barrier.wall) {
            continue;
        }

        for (const math::Vec2 end : {barrier.side.start, barrier.side.end}) {
            // Walls on both sides of a gap narrower than the agent each push the path onto the other one, so a corner that the path turns around already never comes in again.
            if (std::ranges::any_of(turns, [end](const Turn& turn) { return turn.corner == end; })) {
                continue;
            }

            const float along = math::Vec2::dot(end - leg.start, leg.direction);
            const float offset = math::Vec2::cross(leg.direction, end - leg.start);
            if (along <= NavGraph2D::kEdgeTolerance || along >= length - NavGraph2D::kEdgeTolerance || std::fabs(offset) >= radius * 2.0F) {
                continue;
            }

            const float room = getRoom(end, radius);
            const Placement placement = placeOnString(end, barrier, leg);
            const float gap = getGap(leg, end, placement.side, room);
            if (gap < deepestGap) {
                deepestGap = gap;
                deepest = Turn{.corner = end, .side = placement.side, .radius = room, .place = placement.place};
            }
        }
    }

    return deepest;
}

void TautPath2D::widen(const NavGraph2D& graph, const NavQueryFilter2D& filter, float radius) {
    turns.clear();
    for (std::size_t index = 1; index + 1 < string.size(); ++index) {
        const Corner& corner = string[index];
        float room = 0.0F;
        if (radius > 0.0F) {
            // Only walls keep the radius away, so the path passes right along the border of an area.
            graph.collectWalls(math::Rect2D::fromCenter(corner.point, math::Vec2{NavGraph2D::kEdgeTolerance, NavGraph2D::kEdgeTolerance} * 2.0F), found);
            const bool wall = std::ranges::any_of(found, [&](std::uint32_t entry) { return isSame(graph.getWalls()[entry].start, corner.point) || isSame(graph.getWalls()[entry].end, corner.point); });
            room = wall ? getRoom(corner.point, radius) : 0.0F;
        }
        turns.push_back({.corner = corner.point, .side = corner.side, .radius = room, .place = static_cast<float>(index)});
    }
    if (radius <= 0.0F) {
        return;
    }

    // A corner comes in only while the path does not turn around it yet, and one that comes back after the path let go of it stays, so each corner comes in at most twice and the turns settle.
    released.clear();
    std::size_t index = 0;
    while (index <= turns.size()) {
        // The circles of the turns around a corner may keep the path off it, so it turns there no more.
        if (index > 0 && isIdle(index - 1)) {
            --index;
            released.push_back(turns[index].corner);
            turns.erase(turns.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }

        if (std::optional<Turn> turn = findTurn(graph, filter, getLeg(index, index), radius)) {
            turn->kept = std::ranges::find(released, turn->corner) != released.end();
            turns.insert(turns.begin() + static_cast<std::ptrdiff_t>(index), *turn);
        } else {
            ++index;
        }
    }
}

void TautPath2D::collectCorners(const Turn& turn, math::Vec2 in, float angle, int count) {
    corners.clear();
    const float slice = angle / static_cast<float>(count);
    const float reach = turn.side * turn.radius / math::Math::cos(slice * 0.5F);
    for (int part = 0; part < count; ++part) {
        corners.push_back(turn.corner - in.rotated(slice * (static_cast<float>(part) + 0.5F)).getPerpendicular() * reach);
    }
}

bool TautPath2D::hasRoom(const NavGraph2D& graph, const NavQueryFilter2D& filter, math::Vec2 point, float radius) {
    if (radius <= 0.0F) {
        return true;
    }
    if (graph.findNode(point, filter) == NavGraph2D::kNoNode) {
        return false;
    }

    graph.collectWalls(math::Rect2D::fromCenter(point, math::Vec2{radius, radius} * 2.0F), found);
    return std::ranges::none_of(found, [&](std::uint32_t wall) { return math::Geometry2D::distanceToSegment(graph.getWalls()[wall], point) < radius - NavGraph2D::kEdgeTolerance; });
}

void TautPath2D::bend(const NavGraph2D& graph, const NavQueryFilter2D& filter, NavMesh2D::Path& path) {
    addPoint(path, string.front().point);
    for (std::size_t index = 0; index < turns.size(); ++index) {
        const Turn& turn = turns[index];
        const math::Vec2 in = getLeg(index, index).direction;
        const math::Vec2 out = getLeg(index + 1, index + 1).direction;
        float angle = math::Math::atan2(math::Vec2::cross(in, out), math::Vec2::dot(in, out));
        if (angle * turn.side < 0.0F && math::Vec2::dot(in, out) < 0.0F) {
            angle += turn.side * std::numbers::pi_v<float> * 2.0F;
        }

        // Each turn becomes the corners of a polygon around its circle, one corner for turns up to a right angle and two for wider ones. The corners reach past the circle, so a turn that passes another wall closely takes more of them, which follow the circle more closely.
        int count = std::fabs(angle) > std::numbers::pi_v<float> * 0.5F ? 2 : 1;
        collectCorners(turn, in, angle, count);
        while (count < kMaxBendCorners && !std::ranges::all_of(corners, [&](math::Vec2 corner) { return hasRoom(graph, filter, corner, turn.radius); })) {
            count *= 2;
            collectCorners(turn, in, angle, count);
        }
        for (const math::Vec2 corner : corners) {
            addPoint(path, corner);
        }
    }
    addPoint(path, string.back().point);
}

void TautPath2D::pull(const NavGraph2D& graph, const NavQueryFilter2D& filter, std::span<const std::uint32_t> corridor, math::Vec2 from, math::Vec2 to, float radius, NavMesh2D::Path& path) {
    portals.assign(1, {.right = from, .left = from});
    for (const std::uint32_t index : corridor) {
        const NavGraph2D::Edge& edge = graph.getEdge(index);

        // An agent that rounds the end of a wall may leave a triangle and come back into it across the same edge, which holds nothing, so the string never crosses it.
        if (portals.back().right == edge.left && portals.back().left == edge.right) {
            portals.pop_back();
            continue;
        }

        portals.push_back({.right = edge.right, .left = edge.left});
    }
    portals.push_back({.right = to, .left = to});

    runFunnel();
    tighten(graph, filter);
    widen(graph, filter, radius);
    bend(graph, filter, path);
}

} // namespace haylen::navigation2d::delaunay
