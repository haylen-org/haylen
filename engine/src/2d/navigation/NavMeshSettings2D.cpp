#include "haylen/2d/navigation/NavMeshSettings2D.hpp"

#include <cmath>
#include <stdexcept>

namespace haylen::navigation2d {

void NavMeshSettings2D::validate() const {
    if (!std::isfinite(tileSize) || tileSize <= 0.0F) {
        throw std::invalid_argument("The setting \"tileSize\" of a navigation mesh must be a finite number above zero.");
    }
    if (maxObstacles == 0 || maxObstacles > kMaxObstacles) {
        throw std::invalid_argument("The setting \"maxObstacles\" of a navigation mesh must be a whole number from 1 to 65536.");
    }
    if (bounds && (!(bounds->width > 0.0F) || !(bounds->height > 0.0F) || !bounds->getMin().isFinite() || !bounds->getMax().isFinite())) {
        throw std::invalid_argument("The setting \"bounds\" of a navigation mesh must be a rectangle of finite numbers whose width and height are above zero.");
    }
}

} // namespace haylen::navigation2d
