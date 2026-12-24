#pragma once

#include <cstdint>
#include <vector>

#include "haylen/3d/spatial/AabbTree3D.hpp"
#include "haylen/3d/spatial/Bvh3D.hpp"
#include "haylen/3d/spatial/HashGrid3D.hpp"
#include "haylen/3d/spatial/KdTree3D.hpp"
#include "haylen/3d/spatial/Octree3D.hpp"
#include "haylen/3d/spatial/SpatialRayHit3D.hpp"
#include "haylen/lua/Type.hpp"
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

namespace haylen::lua {

template <> struct Type<lua::spatial3d::ScriptedIndex3D<haylen::spatial3d::HashGrid3D>> {
    static constexpr const char* kName = "haylen.HashGrid3D";
    using Storage = lua::spatial3d::ScriptedIndex3D<haylen::spatial3d::HashGrid3D>;
};

template <> struct Type<lua::spatial3d::ScriptedIndex3D<haylen::spatial3d::Octree3D>> {
    static constexpr const char* kName = "haylen.Octree3D";
    using Storage = lua::spatial3d::ScriptedIndex3D<haylen::spatial3d::Octree3D>;
};

template <> struct Type<lua::spatial3d::ScriptedIndex3D<haylen::spatial3d::AabbTree3D>> {
    static constexpr const char* kName = "haylen.AabbTree3D";
    using Storage = lua::spatial3d::ScriptedIndex3D<haylen::spatial3d::AabbTree3D>;
};

template <> struct Type<lua::spatial3d::ScriptedIndex3D<haylen::spatial3d::Bvh3D>> {
    static constexpr const char* kName = "haylen.Bvh3D";
    using Storage = lua::spatial3d::ScriptedIndex3D<haylen::spatial3d::Bvh3D>;
};

template <> struct Type<lua::spatial3d::ScriptedIndex3D<haylen::spatial3d::KdTree3D>> {
    static constexpr const char* kName = "haylen.KdTree3D";
    using Storage = lua::spatial3d::ScriptedIndex3D<haylen::spatial3d::KdTree3D>;
};

} // namespace haylen::lua
