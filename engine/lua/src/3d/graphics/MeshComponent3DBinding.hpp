#pragma once

struct lua_State;

namespace haylen::lua::graphics3d {

// Adds the functions of `haylen.graphics3d` that show the `mesh3d` components of 3D nodes: `attachTree` and `detachTree`, which give a tree its render world, and `setMesh`, which gives a component its mesh and materials.
class MeshComponent3DBinding final {
  public:
    static int attachTree(lua_State* L);
    static int detachTree(lua_State* L);
    static int setMesh(lua_State* L);
};

} // namespace haylen::lua::graphics3d
