#include "3d/terrain/TileMap3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/MeshData3DBinding.hpp"
#include "3d/graphics/MeshTools3DBinding.hpp"
#include "3d/navigation/SourceGeometry3DBinding.hpp"
#include "3d/procedural/TileGrid3DBinding.hpp"
#include "3d/spatial/Cell3DBinding.hpp"
#include "3d/terrain/Tileset3DBinding.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::terrain3d {

using haylen::spatial3d::Cell3D;
using haylen::terrain3d::TileMap3D;
using haylen::terrain3d::TileMapBake3D;
using haylen::terrain3d::TileOrientation3D;
using haylen::terrain3d::Tileset3D;
using lua::spatial3d::Cell3DBinding;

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
    map.setTile(Cell3DBinding::read(L, 2), readTile(L, 3, map));
    return 0;
}

int TileMap3DBinding::fill(lua_State* L) {
    TileMap3D& map = lua::Userdata::check<TileMap3D>(L, 1);
    map.fill(Cell3DBinding::read(L, 2), Cell3DBinding::read(L, 3), readTile(L, 4, map));
    return 0;
}

int TileMap3DBinding::tileAt(lua_State* L) {
    const TileMap3D::Tile tile = lua::Userdata::check<TileMap3D>(L, 1).getTile(Cell3DBinding::read(L, 2));
    lua_pushinteger(L, tile.tile);
    lua_pushinteger(L, tile.orientation.turns);
    lua::Stack::push(L, tile.orientation.up);
    return 3;
}

// Takes the cells of a `TileGrid3D` with `setTiles(grid[, corner])`.
int TileMap3DBinding::setTiles(lua_State* L) {
    const Cell3D corner = lua_isnoneornil(L, 3) ? Cell3D{} : Cell3DBinding::read(L, 3);
    lua::Userdata::check<TileMap3D>(L, 1).setTiles(lua::Userdata::check<haylen::procedural3d::TileGrid3D>(L, 2), corner);
    return 0;
}

int TileMap3DBinding::clear(lua_State* L) {
    lua::Userdata::check<TileMap3D>(L, 1).clear();
    return 0;
}

TileMap3D::Region TileMap3DBinding::readRegion(lua_State* L, const lua::Options& fields) {
    TileMap3D::Region region;
    if (fields.push("corner")) {
        region.corner = Cell3DBinding::read(L, lua_gettop(L));
        lua_pop(L, 1);
    }

    fields.read("width", region.width);
    fields.read("height", region.height);
    fields.read("depth", region.depth);
    return region;
}

int TileMap3DBinding::readCells(lua_State* L) {
    const TileMap3D& map = lua::Userdata::check<TileMap3D>(L, 1);
    const TileMap3D::Region region = readRegion(L, lua::Options(L, 2, {std::span(kRegionFields).first(4)}));
    const std::vector<TileMap3D::Tile> cells = map.readCells(region);
    lua_createtable(L, 0, static_cast<int>(kRegionFields.size()));
    Cell3DBinding::push(L, region.corner);
    lua_setfield(L, -2, "corner");
    lua_pushinteger(L, region.width);
    lua_setfield(L, -2, "width");
    lua_pushinteger(L, region.height);
    lua_setfield(L, -2, "height");
    lua_pushinteger(L, region.depth);
    lua_setfield(L, -2, "depth");
    lua_createtable(L, static_cast<int>(cells.size()), 0);
    lua_createtable(L, static_cast<int>(cells.size()), 0);
    for (std::size_t index = 0; index < cells.size(); ++index) {
        const auto place = static_cast<lua_Integer>(index + 1);
        lua_pushinteger(L, cells[index].tile);
        lua_rawseti(L, -3, place);
        lua_pushinteger(L, cells[index].orientation.getIndex());
        lua_rawseti(L, -2, place);
    }

    lua_setfield(L, -3, "orientations");
    lua_setfield(L, -2, "tiles");
    return 1;
}

int TileMap3DBinding::writeCells(lua_State* L) {
    TileMap3D& map = lua::Userdata::check<TileMap3D>(L, 1);
    const lua::Options fields(L, 2, {kRegionFields});
    const TileMap3D::Region region = readRegion(L, fields);
    if (!fields.push("tiles") || !lua_istable(L, -1)) {
        throw std::invalid_argument("A region of cells needs its \"tiles\", a list with the number or the name of the tile of each cell, or -1 for an empty one.");
    }

    std::vector<TileMap3D::Tile> cells(static_cast<std::size_t>(lua_rawlen(L, -1)));
    for (std::size_t index = 0; index < cells.size(); ++index) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(index + 1));
        cells[index].tile = Tileset3DBinding::readTile(L, lua_gettop(L), *map.getTileset());
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    if (fields.push("orientations")) {
        const auto orientations = lua::Stack::read<std::vector<int>>(L, -1);
        lua_pop(L, 1);
        if (orientations.size() != cells.size()) {
            throw std::invalid_argument(std::format("A region of cells needs an orientation for each of its {} tiles, but it was given {}.", cells.size(), orientations.size()));
        }

        for (std::size_t index = 0; index < cells.size(); ++index) {
            cells[index].orientation = TileOrientation3D::fromIndex(orientations[index]);
        }
    }

    map.writeCells(region, cells);
    return 0;
}

int TileMap3DBinding::cellAt(lua_State* L) {
    Cell3DBinding::push(L, lua::Userdata::check<TileMap3D>(L, 1).getCell(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int TileMap3DBinding::centerOf(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TileMap3D>(L, 1).getCenter(Cell3DBinding::read(L, 2)));
    return 1;
}

int TileMap3DBinding::placement(lua_State* L) {
    const TileMap3D& map = lua::Userdata::check<TileMap3D>(L, 1);
    lua::Stack::push(L, map.getTransform() * map.getPlacement(Cell3DBinding::read(L, 2), readOrientation(L, 3)));
    return 1;
}

int TileMap3DBinding::raycast(lua_State* L) {
    const std::optional<TileMap3D::Hit> hit = lua::Userdata::check<TileMap3D>(L, 1).raycast(lua::Stack::read<haylen::math::Ray3D>(L, 2));
    if (!hit) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 7);
    Cell3DBinding::push(L, hit->cell);
    lua_setfield(L, -2, "cell");
    lua::Stack::push(L, hit->side);
    lua_setfield(L, -2, "side");
    Cell3DBinding::push(L, hit->neighbor);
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
    const std::optional<std::pair<Cell3D, Cell3D>> extent = lua::Userdata::check<TileMap3D>(L, 1).getExtent();
    if (!extent) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    Cell3DBinding::push(L, extent->first);
    lua_setfield(L, -2, "min");
    Cell3DBinding::push(L, extent->second);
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
    lua::ClassBuilder<TileMap3D>(L).function("setTile", &lua::Binding::native<&setTile>).function("fill", &lua::Binding::native<&fill>).function("tileAt", &lua::Binding::native<&tileAt>).function("setTiles", &lua::Binding::native<&setTiles>).function("clear", &lua::Binding::native<&clear>).function("readCells", &lua::Binding::native<&readCells>).function("writeCells", &lua::Binding::native<&writeCells>).function("cellAt", &lua::Binding::native<&cellAt>).function("centerOf", &lua::Binding::native<&centerOf>).function("placement", &lua::Binding::native<&placement>).function("raycast", &lua::Binding::native<&raycast>).function("addTo", &lua::Binding::native<&addTo>).function("save", &lua::Binding::native<&save>).function("restore", &lua::Binding::native<&restore>).function("bake", &lua::Binding::native<&bake>).function("bakeAsync", &lua::Binding::native<&bakeAsync>).property("tileset", &lua::Binding::native<&getTileset>).property("cellSize", &lua::Binding::native<&getCellSize>).property("transform", &lua::Binding::native<&getTransform>, &lua::Binding::native<&setTransform>).property("tileCount", &lua::Binding::native<&getTileCount>).property("extent", &lua::Binding::native<&getExtent>).property("revision", &lua::Binding::native<&getRevision>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<TileMap3D>>).install();
    lua::RegisteredObjects::add<TileMap3D>(L);
}

} // namespace haylen::lua::terrain3d
