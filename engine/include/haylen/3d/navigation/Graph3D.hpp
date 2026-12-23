#pragma once

#include "haylen/math/Vec3.hpp"
#include "haylen/navigation/Graph.hpp"

namespace haylen::navigation3d {

// The graph of waypoints of `navigation::Graph` over points of 3D in meters, whose distances count the height too, such as the lanes and the ramps of a city.
class Graph3D final : public navigation::Graph<math::Vec3> {};

} // namespace haylen::navigation3d

namespace haylen::navigation {

extern template class Graph<math::Vec3>;

} // namespace haylen::navigation
