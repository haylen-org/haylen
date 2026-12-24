#include "3d/procedural/TileGrid3DBinding.hpp"

#include <optional>

#include "3d/procedural/Procedural3DBinding.hpp"
#include "3d/spatial/Cell3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::procedural3d {

using haylen::core::FloatBuffer;
using haylen::procedural3d::TileGrid3D;
using lua::spatial3d::Cell3DBinding;

int TileGrid3DBinding::newTileGrid(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kGridFields});
    int width = 1;
    int height = 1;
    int depth = 1;
    fields.read("width", width);
    fields.read("height", height);
    fields.read("depth", depth);
    lua::Userdata::emplace<TileGrid3D>(L, std::make_shared<TileGrid3D>(width, height, depth));
    return 1;
}

// Returns the tile of a cell and its quarter turns, -1 and 0 for an empty cell or one outside the grid.
int TileGrid3DBinding::tileAt(lua_State* L) {
    const TileGrid3D::Tile tile = lua::Userdata::check<TileGrid3D>(L, 1).getTile(Cell3DBinding::read(L, 2));
    lua_pushinteger(L, tile.tile);
    lua_pushinteger(L, tile.turns);
    return 2;
}

// Puts a tile into a cell with `setTile(cell, tile[, turns])`.
int TileGrid3DBinding::setTile(lua_State* L) {
    const int turns = lua_isnoneornil(L, 4) ? 0 : lua::Stack::read<int>(L, 4);
    lua::Userdata::check<TileGrid3D>(L, 1).setTile(Cell3DBinding::read(L, 2), {lua::Stack::read<int>(L, 3), turns});
    return 0;
}

// Returns the matrix of every copy of a tile with `matrices(tile[, {cellSize, origin}])`, 16 floats by columns for each, as the copies of a mesh instance take them.
int TileGrid3DBinding::matrices(lua_State* L) {
    const TileGrid3D& grid = lua::Userdata::check<TileGrid3D>(L, 1);
    const int tile = lua::Stack::read<int>(L, 2);
    TileGrid3D::Layout layout;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kLayoutFields})) {
        fields->read("cellSize", layout.cellSize);
        fields->read("origin", layout.origin);
    }

    lua::Userdata::emplace<FloatBuffer>(L, Procedural3DBinding::toBuffer(grid.getTransforms(tile, layout)));
    return 1;
}

int TileGrid3DBinding::width(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<TileGrid3D>(L, 1).getWidth());
    return 1;
}

int TileGrid3DBinding::height(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<TileGrid3D>(L, 1).getHeight());
    return 1;
}

int TileGrid3DBinding::depth(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<TileGrid3D>(L, 1).getDepth());
    return 1;
}

void TileGrid3DBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&newTileGrid>);
    lua_setfield(L, -2, "newTileGrid");
}

void TileGrid3DBinding::install(lua_State* L) {
    lua::ClassBuilder<TileGrid3D>(L).function("tileAt", &lua::Binding::native<&tileAt>).function("setTile", &lua::Binding::native<&setTile>).function("matrices", &lua::Binding::native<&matrices>).property("width", &lua::Binding::native<&width>).property("height", &lua::Binding::native<&height>).property("depth", &lua::Binding::native<&depth>).install();
}

} // namespace haylen::lua::procedural3d
