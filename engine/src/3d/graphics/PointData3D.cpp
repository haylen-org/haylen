#include "haylen/3d/graphics/PointData3D.hpp"

#include "3d/graphics/PointListCheck3D.hpp"

namespace haylen::graphics3d {

void PointData3D::validate() const {
    PointListCheck3D::checkPoints("points", points);
    PointListCheck3D::checkColors("points", colors, points.size());
    PointListCheck3D::checkNumbers("points", "sizes", sizes, points.size(), true);
    PointListCheck3D::checkNumbers("points", "rotations", rotations, points.size(), false);
}

} // namespace haylen::graphics3d
