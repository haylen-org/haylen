#pragma once

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::MeshData3D> {
    static constexpr const char* kName = "haylen.MeshData3D";
    using Storage = haylen::graphics3d::MeshData3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `MeshData3D` class of `haylen.graphics3d`, the vertices and triangles of a mesh on the CPU, which the primitives make, the mesh tools change and `newMesh` takes to the GPU.
class MeshData3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates data with `newMeshData(options)`, whose options are the data that `newMesh` takes.
    static int create(lua_State* L);

  private:
    static int copy(lua_State* L);
    static int attribute(lua_State* L);
    static int indices(lua_State* L);
    static int has(lua_State* L);
    static int submeshes(lua_State* L);
    static int lods(lua_State* L);
    static int box(lua_State* L);
    static int sphere(lua_State* L);
    static int morphTargetCount(lua_State* L);
    static int generateNormals(lua_State* L);
    static int generateTangents(lua_State* L);
    static int removeDegenerateTriangles(lua_State* L);
    static int recomputeBounds(lua_State* L);
};

} // namespace haylen::lua::graphics3d
