#include "3d/navigation/recast/AreaFilter.hpp"

#include <DetourNavMesh.h>

namespace haylen::navigation3d::recast {

AreaFilter::AreaFilter(const NavQueryFilter3D& filter) noexcept {
    for (std::uint8_t area = 0; area < NavQueryFilter3D::kAreaCount; ++area) {
        setAreaCost(area, filter.getCost(area));
        if (filter.isExcluded(area)) {
            excludedAreas |= std::uint64_t{1} << area;
        }
    }
}

bool AreaFilter::passFilter(dtPolyRef, const dtMeshTile*, const dtPoly* poly) const {
    return (excludedAreas & (std::uint64_t{1} << poly->getArea())) == 0;
}

} // namespace haylen::navigation3d::recast
