#include "3d/navigation/recast/NearestPolygon3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "3d/navigation/recast/DetourVector3D.hpp"

namespace haylen::navigation3d::recast {

NearestPolygon3D::NearestPolygon3D(const dtNavMeshQuery& meshQuery, math::Vec3 searchPoint, math::Vec3 searchExtents) : query(&meshQuery), point(searchPoint), extents(searchExtents), nearest{.polygon = 0, .position = DetourVector3D::of(searchPoint)} {}

NearestPolygon3D::Result NearestPolygon3D::find(const dtNavMeshQuery& query, const TileGrid3D& grid, math::Vec3 point, math::Vec3 extents, const dtQueryFilter& filter) {
    NearestPolygon3D search(query, point, extents);

    // The part of the box over the grid, a voxel wider so rounding leaves out no polygon at its sides, which the exact extents then check.
    const math::Box3D ground = grid.getGround();
    const float voxel = grid.tileWorld / static_cast<float>(grid.tileCells);
    const float lowX = std::max(point.x - extents.x, ground.min.x);
    const float lowZ = std::max(point.z - extents.z, ground.min.z);
    const float highX = std::min(point.x + extents.x, ground.max.x);
    const float highZ = std::min(point.z + extents.z, ground.max.z);
    if (!(lowX <= highX && lowZ <= highZ)) {
        return search.nearest;
    }

    const std::array<float, 3> center{(lowX + highX) * 0.5F, point.y, (lowZ + highZ) * 0.5F};
    const std::array<float, 3> half{(highX - lowX) * 0.5F + voxel, extents.y, (highZ - lowZ) * 0.5F + voxel};
    if (dtStatusFailed(query.queryPolygons(center.data(), half.data(), &filter, &search))) {
        return {.polygon = 0, .position = DetourVector3D::of(point)};
    }

    return search.nearest;
}

void NearestPolygon3D::process(const dtMeshTile* tile, dtPoly** /*polys*/, dtPolyRef* refs, int count) {
    const std::array<float, 3> center = DetourVector3D::of(point);
    for (std::size_t index = 0; index < static_cast<std::size_t>(count); ++index) {
        std::array<float, 3> closest{};
        bool over = false;
        if (dtStatusFailed(query->closestPointOnPoly(refs[index], center.data(), closest.data(), &over))) {
            continue;
        }

        const math::Vec3 offset = DetourVector3D::toVec3(closest.data()) - point;
        if (std::fabs(offset.x) > extents.x || std::fabs(offset.y) > extents.y || std::fabs(offset.z) > extents.z) {
            continue;
        }

        const float rise = std::max(0.0F, std::fabs(offset.y) - tile->header->walkableClimb);
        const float distance = over ? rise * rise : offset.getLengthSquared();
        if (distance < nearestDistance) {
            nearestDistance = distance;
            nearest = {.polygon = refs[index], .position = closest};
        }
    }
}

} // namespace haylen::navigation3d::recast
