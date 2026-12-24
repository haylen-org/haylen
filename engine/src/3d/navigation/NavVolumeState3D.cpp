#include "3d/navigation/NavVolumeState3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace haylen::navigation3d {

std::uint8_t NavVolume3D::State::getArea(std::string_view name) const {
    if (name == SourceGeometry3D::kNone) {
        return SourceGeometry3D::kNoneArea;
    }

    for (std::size_t index = 0; index < areas.size(); ++index) {
        if (areas[index] == name) {
            return static_cast<std::uint8_t>(index + 1);
        }
    }

    throw std::invalid_argument("The navigation volume has no area \"" + std::string(name) + "\". Name it in a volume of the geometry that it bakes from.");
}

math::Box3D NavVolume3D::State::getCellBox(std::uint32_t cell) const noexcept {
    const CellData& data = cells[cell];
    const Voxel end = getCellEnd(data);
    const math::Vec3 low{static_cast<float>(data.min[0]), static_cast<float>(data.min[1]), static_cast<float>(data.min[2])};
    const math::Vec3 high{static_cast<float>(end[0]), static_cast<float>(end[1]), static_cast<float>(end[2])};
    return {origin + low * settings.cellSize, origin + high * settings.cellSize};
}

std::optional<std::uint32_t> NavVolume3D::State::locate(Voxel voxel) const noexcept {
    if (voxel[0] >= extent[0] || voxel[1] >= extent[1] || voxel[2] >= extent[2]) {
        return std::nullopt;
    }

    Node node = nodes[0];
    int level = levels;
    while (node.kind == NodeKind::Branch) {
        --level;
        const auto shift = static_cast<std::uint32_t>(level);
        const std::uint32_t child = ((voxel[0] >> shift) & 1U) | (((voxel[1] >> shift) & 1U) << 1U) | (((voxel[2] >> shift) & 1U) << 2U);
        node = nodes[node.index + child];
    }

    return node.kind == NodeKind::Open ? std::optional(node.index) : std::nullopt;
}

std::optional<std::uint32_t> NavVolume3D::State::locate(math::Vec3 point) const noexcept {
    const math::Vec3 voxels = toVoxels(point);
    const auto side = static_cast<float>(getSide());
    if (!(voxels.x >= 0.0F && voxels.y >= 0.0F && voxels.z >= 0.0F && voxels.x < side && voxels.y < side && voxels.z < side)) {
        return std::nullopt;
    }

    return locate(Voxel{static_cast<std::uint32_t>(voxels.x), static_cast<std::uint32_t>(voxels.y), static_cast<std::uint32_t>(voxels.z)});
}

std::optional<std::pair<std::uint32_t, math::Vec3>> NavVolume3D::State::findNearest(math::Vec3 point, math::Vec3 extents, const NavQueryFilter3D& filter) const {
    const std::optional<std::uint32_t> holder = locate(point);
    if (holder && !filter.isExcluded(cells[*holder].area)) {
        return std::pair(*holder, point);
    }

    // The voxels that the box of the extents overlaps, which the search reads cell by cell.
    const math::Vec3 low = toVoxels(point - extents);
    const math::Vec3 high = toVoxels(point + extents);
    const auto side = static_cast<float>(getSide());
    if (!(high.x >= 0.0F && high.y >= 0.0F && high.z >= 0.0F && low.x < side && low.y < side && low.z < side)) {
        return std::nullopt;
    }

    // A box whose side lies on the face between two voxels touches both.
    const auto toVoxel = [side](float value) { return static_cast<std::uint32_t>(std::clamp(value, 0.0F, side)); };
    const Voxel min{toVoxel(std::ceil(low.x) - 1.0F), toVoxel(std::ceil(low.y) - 1.0F), toVoxel(std::ceil(low.z) - 1.0F)};
    const Voxel max{toVoxel(std::floor(high.x) + 1.0F), toVoxel(std::floor(high.y) + 1.0F), toVoxel(std::floor(high.z) + 1.0F)};
    const math::Box3D area{point - extents, point + extents};
    const float inset = settings.cellSize * kNearestInset;

    std::optional<std::pair<std::uint32_t, math::Vec3>> nearest;
    float nearestDistance = std::numeric_limits<float>::infinity();
    // clang-format off
    visitCells(min, max, [&](std::uint32_t cell) {
        const math::Box3D box = getCellBox(cell);
        if (filter.isExcluded(cells[cell].area) || !box.intersects(area)) {
            return;
        }

        const math::Vec3 inside{std::min(inset, box.getHalfExtents().x), std::min(inset, box.getHalfExtents().y), std::min(inset, box.getHalfExtents().z)};
        const math::Vec3 candidate = math::Box3D{box.min + inside, box.max - inside}.clamp(point);
        const float distance = math::Vec3::distanceSquared(candidate, point);
        if (distance < nearestDistance) {
            nearestDistance = distance;
            nearest = std::pair(cell, candidate);
        }
    });
    // clang-format on

    return nearest;
}

std::uint32_t NavVolume3D::State::voxelOf(float coordinate, bool below, std::uint32_t side) noexcept {
    const float index = below ? std::ceil(coordinate) - 1.0F : std::floor(coordinate);
    return index >= 0.0F && index < static_cast<float>(side) ? static_cast<std::uint32_t>(index) : std::numeric_limits<std::uint32_t>::max();
}

math::Vec3 NavVolume3D::State::faceNormal(std::size_t axis, float direction) noexcept {
    std::array<float, 3> normal{};
    normal[axis] = direction > 0.0F ? -1.0F : 1.0F;
    return {normal[0], normal[1], normal[2]};
}

bool NavVolume3D::State::passes(std::optional<std::uint32_t> cell, const NavQueryFilter3D& filter, float maxCost) const noexcept {
    if (!cell) {
        return false;
    }

    const std::uint8_t area = cells[*cell].area;
    return !filter.isExcluded(area) && filter.getCost(area) <= maxCost;
}

std::optional<std::uint32_t> NavVolume3D::State::locateStart(const std::array<float, 3>& begin, const std::array<float, 3>& delta, const NavQueryFilter3D& filter, float maxCost) const noexcept {
    const std::uint32_t side = getSide();
    Voxel ahead{};
    Voxel behind{};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        ahead[axis] = voxelOf(begin[axis], delta[axis] < 0.0F, side);
        behind[axis] = voxelOf(begin[axis], delta[axis] >= 0.0F, side);
    }

    const std::array<Voxel, 5> starts{ahead, Voxel{behind[0], ahead[1], ahead[2]}, Voxel{ahead[0], behind[1], ahead[2]}, Voxel{ahead[0], ahead[1], behind[2]}, behind};
    for (const Voxel& start : starts) {
        const std::optional<std::uint32_t> cell = locate(start);
        if (passes(cell, filter, maxCost)) {
            return cell;
        }
    }

    return std::nullopt;
}

NavVolume3D::State::Trace NavVolume3D::State::trace(math::Vec3 start, math::Vec3 end, const NavQueryFilter3D& filter, float maxCost) const noexcept {
    const math::Vec3 from = toVoxels(start);
    const math::Vec3 to = toVoxels(end);
    const std::array<float, 3> begin{from.x, from.y, from.z};
    const std::array<float, 3> delta{to.x - from.x, to.y - from.y, to.z - from.z};
    const std::uint32_t side = getSide();
    std::optional<std::uint32_t> cell = locateStart(begin, delta, filter, maxCost);
    if (!cell) {
        return {.blocked = true, .fraction = 0.0F, .normal = {}};
    }

    float travelled = 0.0F;
    while (true) {
        const CellData& data = cells[*cell];
        const Voxel cellEnd = getCellEnd(data);

        // The fraction of the line where it leaves the cell, and the axes it leaves through there.
        float exit = std::numeric_limits<float>::infinity();
        std::array<bool, 3> leaving{};
        for (std::size_t axis = 0; axis < 3; ++axis) {
            if (delta[axis] == 0.0F) {
                continue;
            }

            const std::uint32_t face = delta[axis] > 0.0F ? cellEnd[axis] : data.min[axis];
            const float fraction = std::max(travelled, (static_cast<float>(face) - begin[axis]) / delta[axis]);
            if (fraction < exit) {
                exit = fraction;
                leaving = {};
            }
            if (fraction == exit) {
                leaving[axis] = true;
            }
        }
        if (exit >= 1.0F) {
            return {};
        }

        // The last voxel of the cell where the line leaves it, and the voxel past each face it leaves through.
        Voxel inner{};
        Voxel next{};
        std::size_t crossed = 0;
        std::size_t leavingCount = 0;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const std::uint32_t low = data.min[axis];
            if (leaving[axis]) {
                inner[axis] = delta[axis] > 0.0F ? cellEnd[axis] - 1U : low;
                next[axis] = delta[axis] > 0.0F ? cellEnd[axis] : low - 1U;
                crossed = axis;
                ++leavingCount;
                continue;
            }

            inner[axis] = std::clamp(voxelOf(begin[axis] + delta[axis] * exit, delta[axis] < 0.0F, side), low, cellEnd[axis] - 1U);
            next[axis] = inner[axis];
        }

        // A line through an edge or a corner passes the cells beside it too, so each of them must let it through.
        if (leavingCount > 1) {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                Voxel beside = inner;
                beside[axis] = next[axis];
                if (leaving[axis] && !passes(locate(beside), filter, maxCost)) {
                    return {.blocked = true, .fraction = exit, .normal = faceNormal(axis, delta[axis])};
                }
            }
        }

        cell = locate(next);
        if (!passes(cell, filter, maxCost)) {
            return {.blocked = true, .fraction = exit, .normal = faceNormal(crossed, delta[crossed])};
        }

        travelled = exit;
    }
}

} // namespace haylen::navigation3d
