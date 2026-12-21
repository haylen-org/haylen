#pragma once

struct lua_State;

namespace haylen::lua::graphics3d {

// Adds the function of `haylen.graphics3d` that shows the `mesh3d` components of 3D nodes in the render world of the world of their tree: `setMesh`, which gives a component its mesh and materials.
class MeshComponent3DBinding final {
  public:
    static int setMesh(lua_State* L);
};

} // namespace haylen::lua::graphics3d
