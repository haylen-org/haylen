#pragma once

#include <cstdint>
#include <vector>

#include "haylen/3d/spatial/SpatialRayHit3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/spatial/Neighbor.hpp"

namespace haylen::lua::spatial3d {

// A 3D spatial structure created from Lua. Lua keys entries by any value, usually the entity table itself, and only the binding knows the ids the structure sees. The lists keep their room between calls, so queries and batches that repeat allocate nothing.
template <typename Structure> struct ScriptedIndex3D {
    Structure index;
    std::uint64_t nextId = 1;
    std::vector<std::uint64_t> ids{};
    std::vector<haylen::math::Box3D> boxes{};
    std::vector<haylen::math::Sphere3D> spheres{};
    std::vector<haylen::spatial3d::SpatialRayHit3D> hits{};
    std::vector<haylen::spatial::Neighbor> neighbors{};
};

} // namespace haylen::lua::spatial3d
