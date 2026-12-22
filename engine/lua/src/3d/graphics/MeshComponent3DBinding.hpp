#pragma once

struct lua_State;

namespace haylen::lua::graphics3d {

// Adds the functions of `haylen.graphics3d` that show the `mesh3d` components of 3D nodes in the render world of the world of their tree: `setMesh`, which gives a component its mesh and materials, and `setMorphWeights` and `morphWeights`, which give and read the weights of the morph targets that it starts from.
class MeshComponent3DBinding final {
  public:
    static int setMesh(lua_State* L);
    static int setMorphWeights(lua_State* L);
    static int getMorphWeights(lua_State* L);
};

} // namespace haylen::lua::graphics3d
