#pragma once

struct lua_State;

namespace haylen::lua::graphics3d {

// Adds the functions of `haylen.graphics3d` that show the `mesh3d` components of 3D nodes in the render world of the world of their tree: `setMesh`, which gives a component its mesh and materials, `setMorphWeights` and `morphWeights`, which give and read the weights of the morph targets that it starts from, `setAttributes` and `attributes`, which give and read what its surface shaders read for it, `setOutline` and `outline`, which give and read the outline of what a node shows, and `setBatch`, `clearBatch` and `batch`, which draw its mesh once for each copy of a batch.
class MeshComponent3DBinding final {
  public:
    static int setMesh(lua_State* L);
    static int setMorphWeights(lua_State* L);
    static int getMorphWeights(lua_State* L);
    static int setAttributes(lua_State* L);
    static int getAttributes(lua_State* L);
    static int setOutline(lua_State* L);
    static int getOutline(lua_State* L);
    static int setBatch(lua_State* L);
    static int clearBatch(lua_State* L);
    static int getBatch(lua_State* L);
};

} // namespace haylen::lua::graphics3d
