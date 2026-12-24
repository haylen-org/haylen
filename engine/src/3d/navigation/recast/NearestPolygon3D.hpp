#pragma once

#include <DetourNavMeshQuery.h>

#include <array>
#include <limits>

#include "3d/navigation/recast/TileGrid3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d::recast {

// The search for the polygon of a mesh closest to a point, within a box of half the size of the extents around it. A polygon over or under the point counts from the height that an agent climbs on, so the ground under a point wins over a wall beside it. The search visits only the tiles of the grid of the mesh, whatever the extents, since Detour visits every tile that a box could hold.
class NearestPolygon3D final : public dtPolyQuery {
  public:
    // The polygon and the point of it, or polygon 0 with the point of the search when the box holds none that the filter passes.
    struct Result {
        dtPolyRef polygon = 0;
        std::array<float, 3> position{};
    };

    [[nodiscard]] static Result find(const dtNavMeshQuery& query, const TileGrid3D& grid, math::Vec3 point, math::Vec3 extents, const dtQueryFilter& filter);

    void process(const dtMeshTile* tile, dtPoly** polys, dtPolyRef* refs, int count) override;

  private:
    NearestPolygon3D(const dtNavMeshQuery& meshQuery, math::Vec3 searchPoint, math::Vec3 searchExtents);

    const dtNavMeshQuery* query = nullptr;
    math::Vec3 point;
    math::Vec3 extents;
    Result nearest;
    float nearestDistance = std::numeric_limits<float>::infinity();
};

} // namespace haylen::navigation3d::recast
