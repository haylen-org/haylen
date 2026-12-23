#include "3d/terrain/TileMap3DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/MeshData3DBinding.hpp"
#include "3d/graphics/MeshTools3DBinding.hpp"
#include "3d/navigation/GeometryBinding.hpp"
#include "3d/procedural/TileGrid3DBinding.hpp"
#include "3d/spatial/CellBinding.hpp"
#include "3d/terrain/Tileset3DBinding.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::terrain3d {

using haylen::spatial3d::Cell;
using haylen::terrain3d::TileMap3D;
using haylen::terrain3d::TileMapBake3D;
using haylen::terrain3d::TileOrientation3D;
using haylen::terrain3d::Tileset3D;
using lua::spatial3d::CellBinding;

TileOrientation3D TileMap3DBinding::readOrientation(lua_State* L, int index) {
    TileOrientation3D orientation;
    if (!lua_isnoneornil(L, index)) {
        orientation.turns = lua::Stack::read<int>(L, index);
    }
    if (!lua_isnoneornil(L, index + 1)) {
        orientation.up = lua::Stack::read<TileOrientation3D::Direction>(L, index + 1);
    }

    return orientation.wrapped();
}

TileMap3D::Tile TileMap3DBinding::readTile(lua_State* L, int index, const TileMap3D& map) {
    return {.tile = Tileset3DBinding::readTile(L, index, *map.getTileset()), .orientation = readOrientation(L, index + 1)};
}

int TileMap3DBinding::newTileMap(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kMapFields});
    if (!fields.push("tileset")) {
        throw std::invalid_argument("A tile map needs a tileset. Make one with \"terrain3d.newTileset\" or load a \".tileset3d\" file.");
    }

    const std::shared_ptr<Tileset3D> tileset = lua::Userdata::checkShared<Tileset3D>(L, -1);
    haylen::math::Vec3 cellSize{1.0F, 1.0F, 1.0F};
    haylen::math::Mat4 transform = haylen::math::Mat4::identity();
    fields.read("cellSize", cellSize);
    fields.read("transform", transform);
    auto map = std::make_shared<TileMap3D>(tileset, cellSize);
    map->setTransform(transform);
    lua::Userdata::emplace<TileMap3D>(L, std::move(map));
    return 1;
}

int TileMap3DBinding::tileOrientation(lua_State* L) {
    const TileOrientation3D orientation = TileOrientation3D::fromRotation(lua::Stack::read<haylen::math::Quat>(L, 1));
    lua_pushinteger(L, orientation.turns);
    lua::Stack::push(L, orientation.up);
    return 2;
}

int TileMap3DBinding::tileRotation(lua_State* L) {
    lua::Stack::push(L, readOrientation(L, 1).toRotation());
    return 1;
}

int TileMap3DBinding::setTile(lua_State* L) {
    TileMap3D& map = lua::Userdata::check<TileMap3D>(L, 1);
    map.setTile(CellBinding::read(L, 2), readTile(L, 3, map));
    return 0;
}

int TileMap3DBinding::fill(lua_State* L) {
    TileMap3D& map = lua::Userdata::check<TileMap3D>(L, 1);
    map.fill(CellBinding::read(L, 2), CellBinding::read(L, 3), readTile(L, 4, map));
    return 0;
}

int TileMap3DBinding::tileAt(lua_State* L) {
    const TileMap3D::Tile tile = lua::Userdata::check<TileMap3D>(L, 1).getTile(CellBinding::read(L, 2));
    lua_pushinteger(L, tile.tile);
    lua_pushinteger(L, tile.orientation.turns);
    lua::Stack::push(L, tile.orientation.up);
    return 3;
}

// Takes the cells of a `TileGrid3D` with `setTiles(grid[, corner])`.
int TileMap3DBinding::setTiles(lua_State* L) {
    const Cell corner = lua_isnoneornil(L, 3) ? Cell{} : CellBinding::read(L, 3);
    lua::Userdata::check<TileMap3D>(L, 1).setTiles(lua::Userdata::check<haylen::procedural3d::TileGrid3D>(L, 2), corner);
    return 0;
}

int TileMap3DBinding::clear(lua_State* L) {
    lua::Userdata::check<TileMap3D>(L, 1).clear();
    return 0;
}

int TileMap3DBinding::cellAt(lua_State* L) {
    CellBinding::push(L, lua::Userdata::check<TileMap3D>(L, 1).getCell(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int TileMap3DBinding::centerOf(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TileMap3D>(L, 1).getCenter(CellBinding::read(L, 2)));
    return 1;
}

int TileMap3DBinding::placement(lua_State* L) {
    const TileMap3D& map = lua::Userdata::check<TileMap3D>(L, 1);
    lua::Stack::push(L, map.getTransform() * map.getPlacement(CellBinding::read(L, 2), readOrientation(L, 3)));
    return 1;
}

int TileMap3DBinding::raycast(lua_State* L) {
    const std::optional<TileMap3D::Hit> hit = lua::Userdata::check<TileMap3D>(L, 1).raycast(lua::Stack::read<haylen::math::Ray3D>(L, 2));
    if (!hit) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 7);
    CellBinding::push(L, hit->cell);
    lua_setfield(L, -2, "cell");
    lua::Stack::push(L, hit->side);
    lua_setfield(L, -2, "side");
    CellBinding::push(L, hit->neighbor);
    lua_setfield(L, -2, "neighbor");
    lua::Stack::push(L, hit->point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, hit->normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, hit->distance);
    lua_setfield(L, -2, "distance");
    lua::Stack::push(L, hit->fraction);
    lua_setfield(L, -2, "fraction");
    return 1;
}

int TileMap3DBinding::addTo(lua_State* L) {
    lua::Userdata::check<TileMap3D>(L, 1).addTo(lua::Userdata::check<haylen::navigation3d::SourceGeometry3D>(L, 2));
    return 0;
}

int TileMap3DBinding::save(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TileMap3D>(L, 1).save());
    return 1;
}

int TileMap3DBinding::restore(lua_State* L) {
    TileMap3D& map = lua::Userdata::check<TileMap3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const haylen::core::Json saved = lua::JsonConverter::read(L, 2);
    map.restore(haylen::core::JsonReader(saved, "the saved tile map"));
    return 0;
}

TileMapBake3D TileMap3DBinding::makeBake(lua_State* L, std::span<const std::string_view> extra) {
    const TileMap3D& map = lua::Userdata::check<TileMap3D>(L, 1);
    TileMapBake3D::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kBakeFields, extra})) {
        fields->read("pieceCells", options.pieceCells);
        if (fields->push("lightmap")) {
            options.lightmap = lua::graphics3d::MeshTools3DBinding::readUnwrap(L, lua_gettop(L), {});
            lua_pop(L, 1);
        }
    }

    return {map, options};
}

std::vector<TileMap3DBinding::Piece> TileMap3DBinding::run(const TileMapBake3D& bake) {
    std::vector<Piece> pieces;
    for (TileMapBake3D::Piece& piece : bake.run()) {
        pieces.push_back({.mesh = std::make_shared<haylen::graphics3d::MeshData3D>(std::move(piece.mesh)), .materials = std::move(piece.materials), .lightmapWidth = piece.lightmapWidth, .lightmapHeight = piece.lightmapHeight});
    }

    return pieces;
}

void TileMap3DBinding::pushPieces(lua_State* L, const std::vector<Piece>& pieces) {
    lua_createtable(L, static_cast<int>(pieces.size()), 0);
    lua_Integer place = 0;
    for (const Piece& piece : pieces) {
        lua_createtable(L, 0, 4);
        lua::Userdata::emplace<haylen::graphics3d::MeshData3D>(L, piece.mesh);
        lua_setfield(L, -2, "mesh");
        lua_createtable(L, static_cast<int>(piece.materials.size()), 0);
        lua_Integer slot = 0;
        for (const haylen::graphics3d::Material3D& material : piece.materials) {
            lua::Stack::push(L, material);
            lua_rawseti(L, -2, ++slot);
        }
        lua_setfield(L, -2, "materials");
        lua_pushinteger(L, piece.lightmapWidth);
        lua_setfield(L, -2, "lightmapWidth");
        lua_pushinteger(L, piece.lightmapHeight);
        lua_setfield(L, -2, "lightmapHeight");
        lua_rawseti(L, -2, ++place);
    }
}

int TileMap3DBinding::bake(lua_State* L) {
    pushPieces(L, run(makeBake(L, {})));
    return 1;
}

int TileMap3DBinding::bakeAsync(lua_State* L) {
    return lua::AsyncJob::run(L, 2, "map:bakeAsync", [work = makeBake(L, lua::Promise::kTieOptions)] { return run(work); }, &pushPieces);
}

int TileMap3DBinding::getTileset(lua_State* L) {
    lua::Userdata::emplace<Tileset3D>(L, lua::Userdata::check<TileMap3D>(L, 1).getTileset());
    return 1;
}

int TileMap3DBinding::getCellSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TileMap3D>(L, 1).getCellSize());
    return 1;
}

int TileMap3DBinding::getTransform(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TileMap3D>(L, 1).getTransform());
    return 1;
}

int TileMap3DBinding::setTransform(lua_State* L) {
    lua::Userdata::check<TileMap3D>(L, 1).setTransform(lua::Stack::read<haylen::math::Mat4>(L, 3));
    return 0;
}

int TileMap3DBinding::getTileCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<TileMap3D>(L, 1).size()));
    return 1;
}

// Returns `{min, max}`, the lowest and the highest cell of the box around the tiles, or nil for an empty map.
int TileMap3DBinding::getExtent(lua_State* L) {
    const std::optional<std::pair<Cell, Cell>> extent = lua::Userdata::check<TileMap3D>(L, 1).getExtent();
    if (!extent) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    CellBinding::push(L, extent->first);
    lua_setfield(L, -2, "min");
    CellBinding::push(L, extent->second);
    lua_setfield(L, -2, "max");
    return 1;
}

int TileMap3DBinding::getRevision(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<TileMap3D>(L, 1).getRevision()));
    return 1;
}

void TileMap3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newTileMap", &lua::Binding::native<&newTileMap>},
        {"tileOrientation", &lua::Binding::native<&tileOrientation>},
        {"tileRotation", &lua::Binding::native<&tileRotation>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void TileMap3DBinding::install(lua_State* L) {
    lua::ClassBuilder<TileMap3D>(L).function("setTile", &lua::Binding::native<&setTile>).function("fill", &lua::Binding::native<&fill>).function("tileAt", &lua::Binding::native<&tileAt>).function("setTiles", &lua::Binding::native<&setTiles>).function("clear", &lua::Binding::native<&clear>).function("cellAt", &lua::Binding::native<&cellAt>).function("centerOf", &lua::Binding::native<&centerOf>).function("placement", &lua::Binding::native<&placement>).function("raycast", &lua::Binding::native<&raycast>).function("addTo", &lua::Binding::native<&addTo>).function("save", &lua::Binding::native<&save>).function("restore", &lua::Binding::native<&restore>).function("bake", &lua::Binding::native<&bake>).function("bakeAsync", &lua::Binding::native<&bakeAsync>).property("tileset", &lua::Binding::native<&getTileset>).property("cellSize", &lua::Binding::native<&getCellSize>).property("transform", &lua::Binding::native<&getTransform>, &lua::Binding::native<&setTransform>).property("tileCount", &lua::Binding::native<&getTileCount>).property("extent", &lua::Binding::native<&getExtent>).property("revision", &lua::Binding::native<&getRevision>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<TileMap3D>>).install();
}

} // namespace haylen::lua::terrain3d
