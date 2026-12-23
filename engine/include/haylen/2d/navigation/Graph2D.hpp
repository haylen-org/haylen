#pragma once

#include "haylen/math/Vec2.hpp"
#include "haylen/navigation/Graph.hpp"

namespace haylen::navigation2d {

// The graph of waypoints of `navigation::Graph` over points of 2D, in the units of the app.
class Graph2D final : public navigation::Graph<math::Vec2> {};

} // namespace haylen::navigation2d

namespace haylen::navigation {

extern template class Graph<math::Vec2>;

} // namespace haylen::navigation
