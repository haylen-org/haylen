#pragma once

#include "haylen/math/Vec2.hpp"
#include "haylen/navigation/GraphSearch.hpp"

namespace haylen::navigation2d {

// The searches of `navigation::GraphSearch` over a graph of 2D.
class GraphSearch2D final : public navigation::GraphSearch<math::Vec2> {};

} // namespace haylen::navigation2d

namespace haylen::navigation {

extern template class GraphSearch<math::Vec2>;

} // namespace haylen::navigation
