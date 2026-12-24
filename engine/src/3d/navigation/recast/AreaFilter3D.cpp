#include "3d/navigation/recast/AreaFilter3D.hpp"

#include <DetourNavMesh.h>

namespace haylen::navigation3d::recast {

AreaFilter3D::AreaFilter3D(const NavQueryFilter3D& filter) noexcept {
    for (std::uint8_t area = 0; area < NavQueryFilter3D::kAreaCount; ++area) {
        setAreaCost(area, filter.getCost(area));
        if (filter.isExcluded(area)) {
            excludedAreas |= std::uint64_t{1} << area;
        }
    }
}

bool AreaFilter3D::passFilter(dtPolyRef, const dtMeshTile*, const dtPoly* poly) const {
    return (excludedAreas & (std::uint64_t{1} << poly->getArea())) == 0;
}

} // namespace haylen::navigation3d::recast
