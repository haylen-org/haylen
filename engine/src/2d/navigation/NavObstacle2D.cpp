#include "haylen/2d/navigation/NavObstacle2D.hpp"

#include <cmath>
#include <stdexcept>

namespace haylen::navigation2d {

void NavObstacle2D::validate() const {
    if (!position.isFinite() || !std::isfinite(rotation)) {
        throw std::invalid_argument("The position and the rotation of an obstacle must be finite numbers.");
    }

    switch (shape) {
    case Shape::Circle:
        if (!std::isfinite(radius) || radius <= 0.0F) {
            throw std::invalid_argument("The radius of a circle obstacle must be a finite number above zero.");
        }
        return;
    case Shape::Box:
        if (!halfExtents.isFinite() || halfExtents.x <= 0.0F || halfExtents.y <= 0.0F) {
            throw std::invalid_argument("The half extents of a box obstacle must be finite numbers above zero.");
        }
        return;
    case Shape::Polygon:
        if (points.size() < 3 || points.size() > kMaxPoints) {
            throw std::invalid_argument("A polygon obstacle needs from 3 to 256 points.");
        }
        for (const math::Vec2 point : points) {
            if (!point.isFinite()) {
                throw std::invalid_argument("The points of a polygon obstacle must be finite numbers.");
            }
        }
        return;
    }
}

} // namespace haylen::navigation2d
