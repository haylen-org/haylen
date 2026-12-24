#pragma once

#include <cstdint>
#include <vector>

#include "haylen/3d/spatial/MeshBvh3D.hpp"

namespace haylen::lua::spatial3d {

// A mesh hierarchy created from Lua, with the list of triangles that its queries refill, so queries that repeat allocate nothing.
struct ScriptedMeshBvh3D {
    haylen::spatial3d::MeshBvh3D mesh;
    std::vector<std::uint32_t> triangles{};
};

} // namespace haylen::lua::spatial3d
