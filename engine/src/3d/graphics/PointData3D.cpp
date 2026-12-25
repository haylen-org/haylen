#include "haylen/3d/graphics/PointData3D.hpp"

#include "3d/graphics/PointListCheck3D.hpp"

namespace haylen::graphics3d {

void PointData3D::validate() const {
    PointListCheck3D::checkPoints("the points of 3D", points);
    PointListCheck3D::checkColors("the points of 3D", colors, points.size());
    PointListCheck3D::checkNumbers("the points of 3D", "sizes", sizes, points.size(), true);
    PointListCheck3D::checkNumbers("the points of 3D", "rotations", rotations, points.size(), false);
}

} // namespace haylen::graphics3d
