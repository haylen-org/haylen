#pragma once

#include "haylen/3d/graphics/Parameters3D.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// The Lua functions of the parameters that many materials share: those of the scene in `haylen.graphics3d` and those of the views in `Camera3D`.
class Parameters3DBinding final {
  public:
    // Sets parameters of the scene with `setParameters(name, values)`, which keeps the uniforms of the collection that `values` leaves out.
    static int setParameters(lua_State* L);

    // Returns the parameters of a collection of the scene with `parameters(name)`, or nil for one that was never set.
    static int getParameters(lua_State* L);

    // Takes a collection of the scene away with `removeParameters(name)` and returns whether it was there.
    static int removeParameters(lua_State* L);

    // Updates and removes parameters of the views of a camera with `camera:updateParameters(name, values)` and `camera:removeParameters(name)`.
    static int updateCameraParameters(lua_State* L);
    static int removeCameraParameters(lua_State* L);

    // The property `parameters` of a camera, a table of every collection by its name, which replaces them all when set.
    static int getCameraCollections(lua_State* L);
    static int setCameraCollections(lua_State* L);

  private:
    // Hands the name and the value of each uniform of the table at the index to `store`.
    template <typename Store> static void readValues(lua_State* L, int index, Store&& store);
    static void pushValues(lua_State* L, const haylen::graphics3d::Parameters3D::Collection& collection);
};

} // namespace haylen::lua::graphics3d
