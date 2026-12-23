#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/procedural/TileGrid3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::procedural3d::TileGrid3D> {
    static constexpr const char* kName = "haylen.TileGrid3D";
    using Storage = std::shared_ptr<haylen::procedural3d::TileGrid3D>;
};

} // namespace haylen::lua

namespace haylen::lua::procedural3d {

// Installs the `TileGrid3D` class of `haylen.procedural3d` and the function that makes one.
class TileGrid3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kGridFields{"width", "height", "depth"};
    static constexpr std::array<std::string_view, 2> kLayoutFields{"cellSize", "origin"};

    static int newTileGrid(lua_State* L);
    static int tileAt(lua_State* L);
    static int setTile(lua_State* L);
    static int matrices(lua_State* L);
    static int width(lua_State* L);
    static int height(lua_State* L);
    static int depth(lua_State* L);
};

} // namespace haylen::lua::procedural3d
