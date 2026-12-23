#include "3d/terrain/TerrainTiles3DBinding.hpp"

#include <lua.hpp>

#include <array>
#include <memory>
#include <optional>
#include <span>

#include "3d/terrain/Terrain3DBinding.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "math/Geometry3DBinding.hpp"

namespace haylen::lua::terrain3d {

using haylen::terrain3d::Terrain3D;
using haylen::terrain3d::TerrainLod3D;
using haylen::terrain3d::TerrainTiles3D;

// Makes the tiles with `newTiles({tile, loadRadius, unloadRadius})`, where `tile` holds the options of the terrain of every tile.
int TerrainTiles3DBinding::newTiles(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kFields});
    TerrainTiles3D::Options options;
    lua_getfield(L, 1, "tile");
    options.tile = Terrain3DBinding::readOptions(L, lua_gettop(L));
    lua_pop(L, 1);
    fields.read("loadRadius", options.loadRadius);
    fields.read("unloadRadius", options.unloadRadius);
    lua::Userdata::emplace<TerrainTiles3D>(L, std::make_shared<TerrainTiles3D>(options));
    return 1;
}

TerrainTiles3D::Key TerrainTiles3DBinding::readKey(lua_State* L, int index) {
    return {.column = lua::Stack::read<int>(L, index), .row = lua::Stack::read<int>(L, index + 1)};
}

void TerrainTiles3DBinding::pushKeys(lua_State* L, const std::vector<TerrainTiles3D::Key>& keys) {
    lua_createtable(L, static_cast<int>(keys.size()), 0);
    for (std::size_t index = 0; index < keys.size(); ++index) {
        lua_createtable(L, 0, 2);
        lua_pushinteger(L, keys[index].column);
        lua_setfield(L, -2, "column");
        lua_pushinteger(L, keys[index].row);
        lua_setfield(L, -2, "row");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

// Brings the tiles up to date with `update(viewer)` and returns `{wanted, released}`, lists of `{column, row}` with the wanted tiles nearest first.
int TerrainTiles3DBinding::update(lua_State* L) {
    TerrainTiles3D& tiles = lua::Userdata::check<TerrainTiles3D>(L, 1);
    const TerrainTiles3D::Changes& changes = tiles.update(lua::Stack::read<haylen::math::Vec3>(L, 2));
    lua_createtable(L, 0, 2);
    pushKeys(L, changes.wanted);
    lua_setfield(L, -2, "wanted");
    pushKeys(L, changes.released);
    lua_setfield(L, -2, "released");
    return 1;
}

// Makes the terrain of a tile with `newTile(column, row)`, with the options of its place, which the app fills and places.
int TerrainTiles3DBinding::newTile(lua_State* L) {
    const TerrainTiles3D& tiles = lua::Userdata::check<TerrainTiles3D>(L, 1);
    lua::Userdata::emplace<Terrain3D>(L, std::make_shared<Terrain3D>(tiles.getTileOptions(readKey(L, 2))));
    return 1;
}

int TerrainTiles3DBinding::place(lua_State* L) {
    TerrainTiles3D& tiles = lua::Userdata::check<TerrainTiles3D>(L, 1);
    const TerrainTiles3D::Key key = readKey(L, 2);
    tiles.place(key, lua::Userdata::checkShared<Terrain3D>(L, 4));
    return 0;
}

int TerrainTiles3DBinding::find(lua_State* L) {
    const TerrainTiles3D& tiles = lua::Userdata::check<TerrainTiles3D>(L, 1);
    std::shared_ptr<Terrain3D> terrain = tiles.share(readKey(L, 2));
    if (!terrain) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<Terrain3D>(L, std::move(terrain));
    return 1;
}

int TerrainTiles3DBinding::isWanted(lua_State* L) {
    const TerrainTiles3D& tiles = lua::Userdata::check<TerrainTiles3D>(L, 1);
    lua::Stack::push(L, tiles.isWanted(readKey(L, 2)));
    return 1;
}

int TerrainTiles3DBinding::heightAt(lua_State* L) {
    const TerrainTiles3D& tiles = lua::Userdata::check<TerrainTiles3D>(L, 1);
    const std::optional<float> value = tiles.getHeight(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3));
    if (!value) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *value);
    return 1;
}

int TerrainTiles3DBinding::normalAt(lua_State* L) {
    const TerrainTiles3D& tiles = lua::Userdata::check<TerrainTiles3D>(L, 1);
    const std::optional<haylen::math::Vec3> value = tiles.getNormal(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3));
    if (!value) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *value);
    return 1;
}

int TerrainTiles3DBinding::raycast(lua_State* L) {
    const TerrainTiles3D& tiles = lua::Userdata::check<TerrainTiles3D>(L, 1);
    lua::math::Geometry3DBinding::pushHit(L, tiles.raycast(lua::Stack::read<haylen::math::Ray3D>(L, 2)));
    return 1;
}

// Picks the chunks of every placed tile for a viewer with `selectChunks(viewer[, {lodDistance}])`, so the chunks of tiles side by side meet without cracks.
int TerrainTiles3DBinding::selectChunks(lua_State* L) {
    const TerrainTiles3D& tiles = lua::Userdata::check<TerrainTiles3D>(L, 1);
    TerrainLod3D lod;
    const std::span<const TerrainLod3D::Chunk> chunks = lod.select(tiles.getTiles(), lua::Stack::read<haylen::math::Vec3>(L, 2), Terrain3DBinding::readLodOptions(L, 3));
    Terrain3DBinding::pushChunks(L, tiles.getTiles(), chunks);
    return 1;
}

int TerrainTiles3DBinding::newChunkMesh(lua_State* L) {
    const TerrainTiles3D& tiles = lua::Userdata::check<TerrainTiles3D>(L, 1);
    Terrain3DBinding::pushChunkMesh(L, tiles.getTiles(), Terrain3DBinding::readChunk(L, 2, tiles.getTiles()));
    return 1;
}

int TerrainTiles3DBinding::position(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TerrainTiles3D>(L, 1).getOptions().tile.position);
    return 1;
}

int TerrainTiles3DBinding::setPosition(lua_State* L) {
    lua::Userdata::check<TerrainTiles3D>(L, 1).setPosition(lua::Stack::read<haylen::math::Vec3>(L, 2));
    return 0;
}

int TerrainTiles3DBinding::tileCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<TerrainTiles3D>(L, 1).getTiles().size()));
    return 1;
}

void TerrainTiles3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newTiles", &lua::Binding::native<&newTiles>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void TerrainTiles3DBinding::install(lua_State* L) {
    lua::ClassBuilder<TerrainTiles3D>(L).function("update", &lua::Binding::native<&update>).function("newTile", &lua::Binding::native<&newTile>).function("place", &lua::Binding::native<&place>).function("find", &lua::Binding::native<&find>).function("isWanted", &lua::Binding::native<&isWanted>).function("heightAt", &lua::Binding::native<&heightAt>).function("normalAt", &lua::Binding::native<&normalAt>).function("raycast", &lua::Binding::native<&raycast>).function("selectChunks", &lua::Binding::native<&selectChunks>).function("newChunkMesh", &lua::Binding::native<&newChunkMesh>).property("position", &lua::Binding::native<&position>, &lua::Binding::native<&setPosition>).property("tileCount", &lua::Binding::native<&tileCount>).install();
}

} // namespace haylen::lua::terrain3d
