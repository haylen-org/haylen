#include "2d/tiled/MapBuilderBinding.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>

#include "2d/spatial/GridBinding.hpp"
#include "2d/tiled/TiledBinding.hpp"
#include "haylen/2d/tiled/AutoMapper.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::lua::tiled {

// Creates a map that the app edits, a copy of a loaded map asset with `tiled.newMap(asset)` or an empty map with `tiled.newMap({orientation, width, height, tileWidth, tileHeight, ...})`.
int MapBuilderBinding::newMap(lua_State* L) {
    if (const haylen::tiled::Map2D* asset = lua::Userdata::test<const haylen::tiled::Map2D>(L, 1)) {
        lua::Userdata::emplace<haylen::tiled::Map2D>(L, std::make_shared<haylen::tiled::Map2D>(*asset));
        return 1;
    }

    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kMapFields});
    auto map = std::make_shared<haylen::tiled::Map2D>();
    std::string orientation = "orthogonal";
    std::string renderOrder = "rightDown";
    std::string staggerAxis = "y";
    std::string staggerIndex = "odd";
    lua::Table::readField(L, 1, "orientation", orientation);
    lua::Table::readField(L, 1, "renderOrder", renderOrder);
    lua::Table::readField(L, 1, "width", map->width);
    lua::Table::readField(L, 1, "height", map->height);
    lua::Table::readField(L, 1, "tileWidth", map->tileSize.x);
    lua::Table::readField(L, 1, "tileHeight", map->tileSize.y);
    lua::Table::readField(L, 1, "infinite", map->infinite);
    lua::Table::readField(L, 1, "staggerAxis", staggerAxis);
    lua::Table::readField(L, 1, "staggerIndex", staggerIndex);
    lua::Table::readField(L, 1, "hexSideLength", map->hexSideLength);
    if (lua_getfield(L, 1, "backgroundColor") != LUA_TNIL) {
        map->backgroundColor = lua::Stack::read<haylen::math::Color>(L, -1);
    }

    lua_pop(L, 1);

    const std::optional<haylen::tiled::Map2D::Orientation> parsedOrientation = haylen::core::EnumNames<haylen::tiled::Map2D::Orientation>::fromName(orientation);
    const std::optional<haylen::tiled::Map2D::RenderOrder> parsedOrder = haylen::core::EnumNames<haylen::tiled::Map2D::RenderOrder>::fromName(renderOrder);
    if (!parsedOrientation || !parsedOrder) {
        return luaL_error(L, "A map has the orientation \"orthogonal\", \"isometric\", \"staggered\", \"hexagonal\" or \"oblique\" and the render order \"rightDown\", \"rightUp\", \"leftDown\" or \"leftUp\".");
    }

    if ((!map->infinite && (map->width < 1 || map->height < 1)) || !(map->tileSize.x > 0.0F && map->tileSize.y > 0.0F)) {
        return luaL_error(L, "A map needs a positive tile size, and a finite map a positive width and height in cells.");
    }

    if (static_cast<std::int64_t>(map->width) * map->height > haylen::tiled::Map2D::kMaxCells) {
        return luaL_error(L, "A map holds at most %d cells.", static_cast<int>(haylen::tiled::Map2D::kMaxCells));
    }

    if ((staggerAxis != "x" && staggerAxis != "y") || (staggerIndex != "odd" && staggerIndex != "even")) {
        return luaL_error(L, "A map staggers along the axis \"x\" or \"y\" from the \"odd\" or \"even\" cells.");
    }

    map->orientation = *parsedOrientation;
    map->renderOrder = *parsedOrder;
    map->staggerX = staggerAxis == "x";
    map->staggerEven = staggerIndex == "even";
    lua::Userdata::emplace<haylen::tiled::Map2D>(L, std::move(map));
    return 1;
}

// Adds a tileset cut from an image with `map:addTileset({name, image or texture, tileWidth, tileHeight, ...})` and returns its first global tile id.
int MapBuilderBinding::addTileset(lua_State* L) {
    haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {kTilesetFields});
    auto tileset = std::make_shared<haylen::tiled::Tileset>();
    lua::Table::readField(L, 2, "name", tileset->name);
    lua::Table::readField(L, 2, "tileWidth", tileset->tileSize.x);
    lua::Table::readField(L, 2, "tileHeight", tileset->tileSize.y);
    lua::Table::readField(L, 2, "margin", tileset->margin);
    lua::Table::readField(L, 2, "spacing", tileset->spacing);
    lua::Table::readField(L, 2, "offsetX", tileset->tileOffset.x);
    lua::Table::readField(L, 2, "offsetY", tileset->tileOffset.y);
    lua::Table::readField(L, 2, "renderGridSize", tileset->renderGridSize);
    lua::Table::readField(L, 2, "preserveAspect", tileset->preserveAspect);
    if (!(tileset->tileSize.x > 0.0F && tileset->tileSize.y > 0.0F)) {
        return luaL_error(L, "A tileset needs a positive tile width and height.");
    }

    // The image of a path comes through the asset cache, and a texture made in code keeps the path it was loaded from, if any.
    if (lua_getfield(L, 2, "texture") != LUA_TNIL) {
        tileset->texture = lua::Stack::read<haylen::graphics::Texture>(L, -1);
        tileset->image = tileset->texture.getLabel();
    } else {
        lua_getfield(L, 2, "image");
        if (!lua_isstring(L, -1)) {
            return luaL_error(L, "A tileset needs the package path of its \"image\" or a \"texture\".");
        }

        tileset->image = lua::Stack::read<std::string>(L, -1);
        lua_pop(L, 1);
        tileset->texture = lua::Runtime::getEngine(L).getAssets().load<haylen::graphics::Texture>("texture", tileset->image, haylen::graphics::TextureAssetOptions::write(lua::TypeConverter::readTextureOptions(L, 2, {kTilesetFields})));
    }

    lua_pop(L, 1);
    tileset->imageSize = tileset->texture.getSize();
    const float stepX = tileset->tileSize.x + static_cast<float>(tileset->spacing);
    const float stepY = tileset->tileSize.y + static_cast<float>(tileset->spacing);
    tileset->columns = static_cast<int>(std::floor((tileset->imageSize.x - static_cast<float>(tileset->margin * 2) + static_cast<float>(tileset->spacing)) / stepX));
    const int rows = static_cast<int>(std::floor((tileset->imageSize.y - static_cast<float>(tileset->margin * 2) + static_cast<float>(tileset->spacing)) / stepY));
    tileset->tileCount = tileset->columns * rows;
    lua::Table::readField(L, 2, "tileCount", tileset->tileCount);

    if (lua_getfield(L, 2, "wangSets") != LUA_TNIL) {
        lua::Table::requireType(L, "wangSets", LUA_TTABLE);
        const int sets = lua_gettop(L);
        for (lua_Integer index = 1; index <= static_cast<lua_Integer>(luaL_len(L, sets)); ++index) {
            lua_rawgeti(L, sets, index);
            const int entry = lua_gettop(L);
            luaL_checktype(L, entry, LUA_TTABLE);
            lua::Table::checkFields(L, entry, {kWangSetFields});
            haylen::tiled::WangSet set{.kind = "corner"};
            lua::Table::readField(L, entry, "name", set.name);
            lua::Table::readField(L, entry, "type", set.kind);
            if (set.kind != "corner" && set.kind != "edge" && set.kind != "mixed") {
                return luaL_error(L, "A Wang set has the type \"corner\", \"edge\" or \"mixed\".");
            }

            std::vector<std::string> colors;
            lua::Table::readField(L, entry, "colors", colors);

            for (std::string& color : colors) {
                set.colors.push_back({.name = std::move(color)});
            }

            if (lua_getfield(L, entry, "tiles") != LUA_TNIL) {
                const int tiles = lua_gettop(L);
                for (lua_Integer place = 1; place <= static_cast<lua_Integer>(luaL_len(L, tiles)); ++place) {
                    lua_rawgeti(L, tiles, place);
                    lua::Table::checkFields(L, -1, {kWangTileFields});
                    std::uint32_t tile = 0;
                    std::vector<int> wangId;
                    lua::Table::readField(L, -1, "tile", tile);
                    lua::Table::readField(L, -1, "wangId", wangId);
                    if (wangId.size() != 8) {
                        return luaL_error(L, "A tile of a Wang set needs \"wangId\", the eight colors of its edges and corners from the top clockwise.");
                    }

                    haylen::tiled::WangSet::Tile parsed{.tileId = tile};
                    for (std::size_t corner = 0; corner < 8; ++corner) {
                        parsed.wangId[corner] = haylen::tiled::WangSet::readColor(haylen::core::Json(wangId[corner]), set.name, tile);
                    }

                    set.tiles.push_back(parsed);
                    lua_pop(L, 1);
                }
            }

            lua_pop(L, 1);
            tileset->wangSets.push_back(std::move(set));
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
    lua::Stack::push(L, map.addTileset(std::move(tileset)));
    return 1;
}

// Adds a layer on top with `map:addLayer({name, kind = 'tile', ...})`.
int MapBuilderBinding::addLayer(lua_State* L) {
    haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {kLayerFields});
    haylen::tiled::Layer layer;
    std::string kind = "tile";
    lua::Table::readField(L, 2, "name", layer.name);
    lua::Table::readField(L, 2, "kind", kind);
    lua::Table::readField(L, 2, "visible", layer.visible);
    lua::Table::readField(L, 2, "opacity", layer.opacity);
    lua::Table::readField(L, 2, "offsetX", layer.offset.x);
    lua::Table::readField(L, 2, "offsetY", layer.offset.y);
    lua::Table::readField(L, 2, "parallaxX", layer.parallax.x);
    lua::Table::readField(L, 2, "parallaxY", layer.parallax.y);
    lua::Table::readField(L, 2, "tint", layer.tint);
    lua::Table::readField(L, 2, "blend", layer.blend);
    if (kind != "tile" && kind != "object") {
        return luaL_error(L, "A layer built in code has the kind \"tile\" or \"object\".");
    }

    layer.kind = kind == "tile" ? haylen::tiled::Layer::Kind::Tile : haylen::tiled::Layer::Kind::Object;
    map.addLayer(std::move(layer));
    return 0;
}

int MapBuilderBinding::removeLayer(lua_State* L) {
    lua::Userdata::check<haylen::tiled::Map2D>(L, 1).removeLayer(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

// Fills cells with `map:fill(layer, grid, firstGid, column, row)`, where the column and the row count from 0 like the cells of the map.
int MapBuilderBinding::fill(lua_State* L) {
    haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    const haylen::spatial2d::CellGrid& grid = lua::Userdata::check<haylen::spatial2d::CellGrid>(L, 3);
    map.fill(lua::Stack::read<std::string_view>(L, 2), grid, lua::Stack::read<std::optional<std::uint32_t>>(L, 4).value_or(1), lua::Stack::read<std::optional<int>>(L, 5).value_or(0), lua::Stack::read<std::optional<int>>(L, 6).value_or(0));
    return 0;
}

// Applies loaded automapping rules with `automap(rules, {seed})`, and returns how many times rules matched. Without a seed the random outputs differ from call to call.
int MapBuilderBinding::automap(lua_State* L) {
    haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    const haylen::tiled::AutoMapper& rules = lua::Userdata::check<haylen::tiled::AutoMapper>(L, 2);
    std::optional<std::uint64_t> seed;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, 3, kAutomapFields, {}, [L, &seed](std::string_view key) {
            lua::Table::readValue(L, key, seed.emplace());
        });
        // clang-format on
    }

    haylen::math::Random random(seed.value_or(std::random_device{}()));
    lua::Stack::push(L, static_cast<lua_Integer>(rules.apply(map, random).matches));
    return 1;
}

int MapBuilderBinding::paintTerrain(lua_State* L) {
    lua::Userdata::check<haylen::tiled::Map2D>(L, 1).paintTerrain(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<std::string_view>(L, 3), lua::Stack::read<int>(L, 4), lua::Stack::read<int>(L, 5), lua::Stack::read<int>(L, 6));
    return 0;
}

int MapBuilderBinding::setChunk(lua_State* L) {
    haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    const haylen::spatial2d::CellGrid& grid = lua::Userdata::check<haylen::spatial2d::CellGrid>(L, 5);
    map.setChunk(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4), grid, lua::Stack::read<std::optional<std::uint32_t>>(L, 6).value_or(1));
    return 0;
}

int MapBuilderBinding::removeChunk(lua_State* L) {
    lua::Userdata::check<haylen::tiled::Map2D>(L, 1).removeChunk(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4));
    return 0;
}

// Returns the Tiled JSON of the map as a table with `map:toJson(path)`, for a file at that package path, the path the map was loaded from by default.
int MapBuilderBinding::toJson(lua_State* L) {
    const haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    const std::string path = lua_isnoneornil(L, 2) ? map.path : lua::Stack::read<std::string>(L, 2);
    lua::JsonConverter::push(L, map.toJson(path));
    return 1;
}

} // namespace haylen::lua::tiled
