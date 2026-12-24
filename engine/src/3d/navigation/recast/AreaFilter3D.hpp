#pragma once

#include <DetourNavMeshQuery.h>

#include <cstdint>

#include "haylen/3d/navigation/NavQueryFilter3D.hpp"

namespace haylen::navigation3d::recast {

// The filter of Detour that a `NavQueryFilter3D` turns into: it passes the polygons of the areas the filter does not exclude and weighs each step by the cost of the area of its polygon.
class AreaFilter3D final : public dtQueryFilter {
  public:
    explicit AreaFilter3D(const NavQueryFilter3D& filter) noexcept;

    bool passFilter(dtPolyRef ref, const dtMeshTile* tile, const dtPoly* poly) const override;

  private:
    std::uint64_t excludedAreas = 0;
};

} // namespace haylen::navigation3d::recast
