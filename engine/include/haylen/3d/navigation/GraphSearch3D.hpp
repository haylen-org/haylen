#pragma once

#include "haylen/math/Vec3.hpp"
#include "haylen/navigation/GraphSearch.hpp"

namespace haylen::navigation3d {

// The searches of `navigation::GraphSearch` over a graph of 3D.
class GraphSearch3D final : public navigation::GraphSearch<math::Vec3> {};

} // namespace haylen::navigation3d

namespace haylen::navigation {

extern template class GraphSearch<math::Vec3>;

} // namespace haylen::navigation
