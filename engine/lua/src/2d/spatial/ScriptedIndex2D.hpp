#pragma once

#include <cstdint>
#include <vector>

#include "haylen/2d/spatial/SpatialRayHit2D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/spatial/Neighbor.hpp"

namespace haylen::lua::spatial2d {

// A 2D spatial structure created from Lua. Lua keys entries by any value, usually the entity table itself, and only the binding knows the ids the structure sees. The lists keep their room between calls, so queries and batches that repeat allocate nothing.
template <typename Structure> struct ScriptedIndex2D {
    Structure index;
    std::uint64_t nextId = 1;
    std::vector<std::uint64_t> ids{};
    std::vector<haylen::math::Rect2D> rects{};
    std::vector<haylen::math::Circle2D> circles{};
    std::vector<haylen::spatial2d::SpatialRayHit2D> hits{};
    std::vector<haylen::spatial::Neighbor> neighbors{};
};

} // namespace haylen::lua::spatial2d
