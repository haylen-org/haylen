#include "haylen/2d/navigation/NavQueryFilter2D.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace haylen::navigation2d {

NavQueryFilter2D::NavQueryFilter2D() noexcept {
    costs.fill(1.0F);
}

void NavQueryFilter2D::requireArea(std::uint8_t area) {
    if (area == 0 || area >= kAreaCount) {
        throw std::invalid_argument("A query filter takes the areas from 1 to 63, not " + std::to_string(area) + ".");
    }
}

void NavQueryFilter2D::setCost(std::uint8_t area, float cost) {
    requireArea(area);
    if (!std::isfinite(cost) || cost < 1.0F) {
        throw std::invalid_argument("The cost of an area of a query filter must be a finite number of at least 1.");
    }

    costs[area] = cost;
}

void NavQueryFilter2D::setExcluded(std::uint8_t area, bool excluded) {
    requireArea(area);
    const std::uint64_t bit = std::uint64_t{1} << area;
    excludedAreas = excluded ? excludedAreas | bit : excludedAreas & ~bit;
}

} // namespace haylen::navigation2d
