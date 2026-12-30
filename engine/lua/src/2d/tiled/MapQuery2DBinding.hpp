#pragma once

#include <array>
#include <string_view>

#include <lua.hpp>

namespace haylen::tiled {
class Map2D;
}

namespace haylen::lua::tiled {
// Binds the ray casts and object outlines of `tiled::MapQuery2D` as methods of `Map2D`. Hits cross into Lua like the ray casts of `haylen.math`, with the cell or the object they hit.
class MapQuery2DBinding final {
  public:
    static int raycastTiles(lua_State* L);
    static int raycastObjects(lua_State* L);
    static int objectOutlines(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kCastFields{"accept"};

    [[nodiscard]] static const haylen::tiled::Map2D& checkMap(lua_State* L);
};

} // namespace haylen::lua::tiled
