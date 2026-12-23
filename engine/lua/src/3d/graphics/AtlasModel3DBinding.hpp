#pragma once

#include "haylen/3d/graphics/AtlasModel3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::AtlasModel3D> {
    static constexpr const char* kName = "haylen.AtlasModel3D";
    using Storage = haylen::graphics3d::AtlasModel3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `AtlasModel3D` class of `haylen.graphics3d`, a model of a `ModelAtlas3D`, which `atlas:addModel` returns.
class AtlasModel3DBinding final {
  public:
    static void install(lua_State* L);
    static void push(lua_State* L, const haylen::graphics3d::AtlasModel3D& model);

  private:
    static int getNode(lua_State* L);
    static int getTexture(lua_State* L);

    // Returns the options with which `graphics2d.draw` draws the picture, one table for each model that every read brings up to date, so a frame that draws the model allocates nothing.
    static int getSprite(lua_State* L);
    static int remove(lua_State* L);
    static int isRemoved(lua_State* L);
};

} // namespace haylen::lua::graphics3d
