#include "haylen/3d/navigation/VolumeSearch3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

#include "3d/navigation/NavVolumeState3D.hpp"

namespace haylen::navigation3d {

bool VolumeSearch3D::isWorse(const Open& lhs, const Open& rhs) const noexcept {
    if (lhs.estimate != rhs.estimate) {
        return lhs.estimate > rhs.estimate;
    }

    return records[lhs.record].cell > records[rhs.record].cell;
}

void VolumeSearch3D::begin(std::size_t cellCount) {
    if (slots.size() < cellCount) {
        slots.resize(cellCount);
    }
    ++visit;
    if (visit == 0) {
        std::ranges::fill(slots, Slot{});
        visit = 1;
    }

    records.clear();
    open.clear();
    expanded = 0;
}

std::uint32_t VolumeSearch3D::reach(std::uint32_t cell) {
    Slot& slot = slots[cell];
    if (slot.visit != visit) {
        slot.visit = visit;
        slot.record = static_cast<std::uint32_t>(records.size());
        records.push_back({.cell = cell, .parent = kNone, .cost = std::numeric_limits<float>::infinity(), .entry = {}, .closed = false});
    }

    return slot.record;
}

void VolumeSearch3D::push(Open entry) {
    open.push_back(entry);
    std::ranges::push_heap(open, [this](const Open& lhs, const Open& rhs) { return isWorse(lhs, rhs); });
}

VolumeSearch3D::Open VolumeSearch3D::pop() {
    std::ranges::pop_heap(open, [this](const Open& lhs, const Open& rhs) { return isWorse(lhs, rhs); });
    const Open entry = open.back();
    open.pop_back();
    return entry;
}

math::Vec3 VolumeSearch3D::getEntry(const NavVolume3D::State& state, std::uint32_t from, std::uint32_t to, math::Vec3 point) noexcept {
    const math::Box3D first = state.getCellBox(from);
    const math::Box3D second = state.getCellBox(to);
    const math::Box3D shared{math::Vec3::max(first.min, second.min), math::Vec3::min(first.max, second.max)};
    return shared.clamp(point);
}

void VolumeSearch3D::findPath(const NavVolume3D& volume, math::Vec3 start, math::Vec3 goal, NavVolume3D::Path& path, const NavVolume3D::QueryOptions& options) {
    options.validate();
    const NavVolume3D::State& state = *volume.state;
    const NavQueryFilter3D defaultFilter;
    const NavQueryFilter3D& filter = options.filter != nullptr ? *options.filter : defaultFilter;
    path.points.clear();
    path.status = NavVolume3D::Path::Status::Complete;
    path.length = 0.0F;

    const std::optional<std::pair<std::uint32_t, math::Vec3>> from = state.findNearest(start, options.searchExtents, filter);
    const std::optional<std::pair<std::uint32_t, math::Vec3>> to = state.findNearest(goal, options.searchExtents, filter);
    if (!from || !to) {
        path.status = NavVolume3D::Path::Status::Outside;
        return;
    }

    const auto [startCell, startPoint] = *from;
    const auto [goalCell, goalPoint] = *to;
    begin(state.cells.size());
    const std::uint32_t first = reach(startCell);
    records[first].cost = 0.0F;
    records[first].entry = startPoint;
    push({.estimate = math::Vec3::distance(startPoint, goalPoint), .record = first});

    // The record closest to the goal so far, which ends a partial path when the goal stays out of reach.
    std::uint32_t closest = first;
    float closestDistance = math::Vec3::distance(state.getCellBox(startCell).clamp(goalPoint), goalPoint);
    bool found = false;
    while (!open.empty()) {
        const Open entry = pop();
        Record& current = records[entry.record];
        if (current.closed) {
            continue;
        }

        current.closed = true;
        ++expanded;
        if (current.cell == goalCell) {
            found = true;
            closest = entry.record;
            break;
        }
        if (expanded >= options.maxNodes) {
            break;
        }

        const std::uint32_t cell = current.cell;
        const math::Vec3 entryPoint = current.entry;
        const float cost = current.cost;
        const float areaCost = filter.getCost(state.cells[cell].area);
        for (std::uint32_t link = state.firstNeighbor[cell]; link < state.firstNeighbor[cell + 1]; ++link) {
            const std::uint32_t neighbor = state.neighbors[link];
            if (filter.isExcluded(state.cells[neighbor].area)) {
                continue;
            }

            // The step from the entry of the cell to the face of the neighbor runs inside the cell, so it costs by the area of the cell.
            const math::Vec3 next = getEntry(state, cell, neighbor, entryPoint);
            const float reached = cost + math::Vec3::distance(entryPoint, next) * areaCost;
            const std::uint32_t record = reach(neighbor);
            Record& target = records[record];
            if (target.closed || reached >= target.cost) {
                continue;
            }

            target.cost = reached;
            target.parent = entry.record;
            target.entry = next;
            push({.estimate = reached + math::Vec3::distance(next, goalPoint), .record = record});

            const float distance = math::Vec3::distance(state.getCellBox(neighbor).clamp(goalPoint), goalPoint);
            if (distance < closestDistance) {
                closestDistance = distance;
                closest = record;
            }
        }
    }

    path.status = found ? NavVolume3D::Path::Status::Complete : NavVolume3D::Path::Status::Partial;
    const math::Vec3 end = found ? goalPoint : state.getCellBox(records[closest].cell).clamp(goalPoint);
    buildPath(state, closest, end, options, filter, path);
}

void VolumeSearch3D::buildPath(const NavVolume3D::State& state, std::uint32_t last, math::Vec3 end, const NavVolume3D::QueryOptions& options, const NavQueryFilter3D& filter, NavVolume3D::Path& path) {
    corridor.clear();
    corners.clear();
    for (std::uint32_t record = last; record != kNone; record = records[record].parent) {
        corridor.push_back(records[record].cell);
        corners.push_back(records[record].entry);
    }
    std::ranges::reverse(corridor);
    std::ranges::reverse(corners);
    corners.push_back(end);

    // The step from each corner to the next lies in one cell of the corridor, so a line that skips corners keeps to areas that cost no more than the cells it replaces.
    path.points.push_back(corners.front());
    std::size_t anchor = 0;
    std::size_t reach = 1;
    float highest = filter.getCost(state.cells[corridor[0]].area);
    while (reach + 1 < corners.size()) {
        const float skipped = std::max(highest, filter.getCost(state.cells[corridor[reach]].area));
        if (options.smooth && !state.trace(corners[anchor], corners[reach + 1], filter, skipped).blocked) {
            highest = skipped;
            ++reach;
            continue;
        }

        if (corners[reach] != path.points.back()) {
            path.points.push_back(corners[reach]);
        }
        anchor = reach;
        highest = filter.getCost(state.cells[corridor[reach]].area);
        ++reach;
    }
    if (corners.back() != path.points.back() || path.points.size() == 1) {
        path.points.push_back(corners.back());
    }

    for (std::size_t index = 1; index < path.points.size(); ++index) {
        path.length += math::Vec3::distance(path.points[index - 1], path.points[index]);
    }
}

} // namespace haylen::navigation3d
