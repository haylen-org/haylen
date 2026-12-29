#include "2d/tiled/MapBuilder2DBinding.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "2d/spatial/CellGrid2DBinding.hpp"
#include "2d/tiled/Tiled2DBinding.hpp"
#include "haylen/2d/tiled/AutoMapper2D.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Property2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::lua::tiled {

// Creates a map that the app edits, a copy of a loaded map asset with `tiled.newMap(asset)` or an empty map with `tiled.newMap({orientation, width, height, tileWidth, tileHeight, ...})`.
int MapBuilder2DBinding::newMap(lua_State* L) {
    if (const haylen::tiled::Map2D* asset = lua::Userdata::test<const haylen::tiled::Map2D>(L, 1)) {
        lua::Userdata::emplace<haylen::tiled::Map2D>(L, std::make_shared<haylen::tiled::Map2D>(*asset));
        return 1;
    }

    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kMapFields});
    auto map = std::make_shared<haylen::tiled::Map2D>();
    std::string orientation = "orthogonal";
    std::string renderOrder = "rightDown";
    fields.read("orientation", orientation);
    fields.read("renderOrder", renderOrder);
    fields.read("width", map->width);
    fields.read("height", map->height);
    fields.read("tileWidth", map->tileSize.x);
    fields.read("tileHeight", map->tileSize.y);
    fields.read("infinite", map->infinite);
    fields.read("staggerAxis", map->staggerAxis);
    fields.read("staggerIndex", map->staggerIndex);
    fields.read("hexSideLength", map->hexSideLength);
    if (lua_getfield(L, 1, "backgroundColor") != LUA_TNIL) {
        map->backgroundColor = lua::Stack::read<haylen::math::Color>(L, -1);
    }

    lua_pop(L, 1);

    const std::optional<haylen::tiled::Map2D::Orientation> parsedOrientation = haylen::core::EnumNames<haylen::tiled::Map2D::Orientation>::fromName(orientation);
    const std::optional<haylen::tiled::Map2D::RenderOrder> parsedOrder = haylen::core::EnumNames<haylen::tiled::Map2D::RenderOrder>::fromName(renderOrder);
    if (!parsedOrientation || !parsedOrder) {
        throw std::runtime_error("A map has the orientation \"orthogonal\", \"isometric\", \"staggered\", \"hexagonal\" or \"oblique\" and the render order \"rightDown\", \"rightUp\", \"leftDown\" or \"leftUp\".");
    }

    if (map->width < 0 || map->height < 0 || (!map->infinite && (map->width == 0 || map->height == 0)) || !(map->tileSize.x > 0.0F && map->tileSize.y > 0.0F)) {
        throw std::runtime_error("A map needs a positive tile size, and a finite map a positive width and height in cells.");
    }

    if (map->hexSideLength < 0) {
        throw std::runtime_error("The \"hexSideLength\" of a map is 0 or more.");
    }

    if (static_cast<std::int64_t>(map->width) * map->height > haylen::tiled::Map2D::kMaxCells) {
        throw std::runtime_error(std::format("A map holds at most {} cells.", haylen::tiled::Map2D::kMaxCells));
    }

    map->orientation = *parsedOrientation;
    map->renderOrder = *parsedOrder;
    lua::Userdata::emplace<haylen::tiled::Map2D>(L, std::move(map));
    return 1;
}

// Adds a tileset cut from an image with `map:addTileset({name, image or texture, tileWidth, tileHeight, ...})` and returns its first global tile id.
int MapBuilder2DBinding::addTileset(lua_State* L) {
    haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fieldsAt2(L, 2, {kTilesetFields});
    auto tileset = std::make_shared<haylen::tiled::Tileset2D>();
    fieldsAt2.read("name", tileset->name);
    fieldsAt2.read("tileWidth", tileset->tileSize.x);
    fieldsAt2.read("tileHeight", tileset->tileSize.y);
    fieldsAt2.read("margin", tileset->margin);
    fieldsAt2.read("spacing", tileset->spacing);
    fieldsAt2.read("offsetX", tileset->tileOffset.x);
    fieldsAt2.read("offsetY", tileset->tileOffset.y);
    fieldsAt2.read("renderGridSize", tileset->renderGridSize);
    fieldsAt2.read("preserveAspect", tileset->preserveAspect);
    if (!(tileset->tileSize.x > 0.0F && tileset->tileSize.y > 0.0F)) {
        throw std::runtime_error("A tileset needs a positive tile width and height.");
    }

    if (tileset->margin < 0 || tileset->spacing < 0) {
        throw std::runtime_error("The \"margin\" and the \"spacing\" of a tileset are 0 or more.");
    }

    // The image of a path comes through the asset cache, and a texture that the app hands over keeps the path it was loaded from, which one made in code lacks.
    if (lua_getfield(L, 2, "texture") != LUA_TNIL) {
        tileset->texture = lua::Stack::read<haylen::graphics::Texture>(L, -1);
        tileset->image = tileset->texture.getPath();
    } else {
        lua_getfield(L, 2, "image");
        if (!lua_isstring(L, -1)) {
            throw std::runtime_error("A tileset needs the package path of its \"image\" or a \"texture\".");
        }

        tileset->image = lua::Stack::read<std::string>(L, -1);
        lua_pop(L, 1);
        haylen::graphics::Texture::Options options = lua::TypeConverter::readTextureOptions(L, 2, {kTilesetFields});
        // The smaller copies of an image whose tiles touch each other would mix the colors of neighbors, so it keeps them only when the app asks.
        if (tileset->spacing == 0 && !options.mipmaps) {
            options.mipmaps = false;
        }

        tileset->texture = lua::Runtime::getEngine(L).getAssets().load<haylen::graphics::Texture>("texture", tileset->image, haylen::graphics::TextureAssetOptions::write(options));
    }

    lua_pop(L, 1);
    tileset->imageSize = tileset->texture.getSize();
    const float stepX = tileset->tileSize.x + static_cast<float>(tileset->spacing);
    const float stepY = tileset->tileSize.y + static_cast<float>(tileset->spacing);
    tileset->columns = static_cast<int>(std::floor((tileset->imageSize.x - static_cast<float>(tileset->margin * 2) + static_cast<float>(tileset->spacing)) / stepX));
    const int rows = static_cast<int>(std::floor((tileset->imageSize.y - static_cast<float>(tileset->margin * 2) + static_cast<float>(tileset->spacing)) / stepY));
    const int held = std::max(tileset->columns, 0) * std::max(rows, 0);
    tileset->tileCount = held;
    fieldsAt2.read("tileCount", tileset->tileCount);
    if (tileset->tileCount > held) {
        throw std::runtime_error(std::format("The image of the tileset \"{}\" holds {} tiles, fewer than its \"tileCount\" of {}.", tileset->name, held, tileset->tileCount));
    }

    if (lua_getfield(L, 2, "wangSets") != LUA_TNIL) {
        lua::Table::requireType(L, "wangSets", LUA_TTABLE);
        const int sets = lua_gettop(L);
        for (lua_Integer index = 1; index <= static_cast<lua_Integer>(luaL_len(L, sets)); ++index) {
            lua_rawgeti(L, sets, index);
            const int entry = lua_gettop(L);
            luaL_checktype(L, entry, LUA_TTABLE);
            const lua::Options entryFields(L, entry, {kWangSetFields});
            haylen::tiled::WangSet2D set;
            entryFields.read("name", set.name);
            entryFields.read("type", set.type);
            entryFields.read("kind", set.kind);
            entryFields.read("tile", set.tile);
            set.properties = readProperties(L, entry);

            if (lua_getfield(L, entry, "colors") != LUA_TNIL) {
                lua::Table::requireType(L, "colors", LUA_TTABLE);
                const int colors = lua_gettop(L);
                for (lua_Integer place = 1; place <= static_cast<lua_Integer>(luaL_len(L, colors)); ++place) {
                    lua_rawgeti(L, colors, place);
                    set.colors.push_back(readWangColor(L, lua_gettop(L)));
                    lua_pop(L, 1);
                }
            }

            lua_pop(L, 1);
            if (lua_getfield(L, entry, "tiles") != LUA_TNIL) {
                const int tiles = lua_gettop(L);
                for (lua_Integer place = 1; place <= static_cast<lua_Integer>(luaL_len(L, tiles)); ++place) {
                    lua_rawgeti(L, tiles, place);
                    const lua::Options topFields(L, -1, {kWangTileFields});
                    std::uint32_t tile = 0;
                    std::vector<int> wangId;
                    topFields.read("tileId", tile);
                    topFields.read("wangId", wangId);
                    if (wangId.size() != 8) {
                        throw std::runtime_error("A tile of a Wang set needs \"wangId\", the eight colors of its edges and corners from the top clockwise.");
                    }

                    haylen::tiled::WangSet2D::Tile parsed{.tileId = tile};
                    for (std::size_t corner = 0; corner < 8; ++corner) {
                        parsed.wangId[corner] = haylen::tiled::WangSet2D::readColor(wangId[corner], set.name, tile);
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

haylen::tiled::WangSet2D::Color MapBuilder2DBinding::readWangColor(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kWangColorFields});
    haylen::tiled::WangSet2D::Color color;
    color.color = haylen::math::Color::white();
    fields.read("name", color.name);
    fields.read("type", color.type);
    fields.read("color", color.color);
    fields.read("tile", color.tile);
    fields.read("probability", color.probability);
    color.properties = readProperties(L, index);
    return color;
}

// Reads the `properties` and the `propertyTypes` of the table, in the order of their names, since a table of Lua has no order.
haylen::tiled::Properties2D MapBuilder2DBinding::readProperties(lua_State* L, int index) {
    const int top = lua_gettop(L);
    std::vector<haylen::tiled::Property2D> items;
    if (lua_getfield(L, index, "properties") == LUA_TNIL) {
        lua_settop(L, top);
        return {};
    }

    lua::Table::requireType(L, "properties", LUA_TTABLE);
    const int values = lua_gettop(L);
    const bool typed = lua_getfield(L, index, "propertyTypes") != LUA_TNIL;
    if (typed) {
        lua::Table::requireType(L, "propertyTypes", LUA_TTABLE);
    }

    const int types = lua_gettop(L);
    for (lua_pushnil(L); lua_next(L, values) != 0; lua_pop(L, 1)) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::runtime_error("The names of the custom properties of a Wang set are strings.");
        }

        haylen::tiled::Property2D& item = items.emplace_back();
        item.name = lua::Stack::read<std::string>(L, -2);
        std::tie(item.type, item.value) = readPropertyValue(L, lua_gettop(L));
        if (typed && lua_getfield(L, types, item.name.c_str()) != LUA_TNIL) {
            item.propertyType = lua::Stack::read<std::string>(L, -1);
        }

        lua_settop(L, types + 2);
    }

    lua_settop(L, top);
    std::ranges::sort(items, {}, &haylen::tiled::Property2D::name);
    return haylen::tiled::Properties2D(std::move(items));
}

// Returns the Tiled type of a value with its JSON, where a list of Lua becomes a list of Tiled and any other table a class.
std::pair<std::string, haylen::core::Json> MapBuilder2DBinding::readPropertyValue(lua_State* L, int index) {
    if (const haylen::math::Color* color = lua::Userdata::test<haylen::math::Color>(L, index)) {
        return {"color", color->toHex()};
    }

    if (lua_type(L, index) == LUA_TNUMBER) {
        return {lua_isinteger(L, index) != 0 ? "int" : "float", lua::JsonConverter::read(L, index)};
    }

    if (lua_type(L, index) == LUA_TBOOLEAN) {
        return {"bool", lua::JsonConverter::read(L, index)};
    }

    if (lua_type(L, index) != LUA_TTABLE) {
        return {"string", lua::Stack::read<std::string>(L, index)};
    }

    const auto count = static_cast<lua_Integer>(lua_rawlen(L, index));
    if (count == 0) {
        return {"class", lua::JsonConverter::read(L, index)};
    }

    luaL_checkstack(L, LUA_MINSTACK, "the custom properties are nested too deeply");
    haylen::core::Json list = haylen::core::Json::array();
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_rawgeti(L, index, place);
        auto [type, value] = readPropertyValue(L, lua_gettop(L));
        list.push_back({{"type", std::move(type)}, {"value", std::move(value)}});
        lua_pop(L, 1);
    }

    return {"list", std::move(list)};
}

// Adds a layer on top with `map:addLayer({name, kind = 'tile', ...})`.
int MapBuilder2DBinding::addLayer(lua_State* L) {
    haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kLayerFields});
    haylen::tiled::Layer2D layer;
    std::string kind = "tile";
    fields.read("name", layer.name);
    fields.read("kind", kind);
    fields.read("visible", layer.visible);
    fields.read("opacity", layer.opacity);
    fields.read("offsetX", layer.offset.x);
    fields.read("offsetY", layer.offset.y);
    fields.read("parallaxX", layer.parallax.x);
    fields.read("parallaxY", layer.parallax.y);
    fields.read("tint", layer.tint);
    fields.read("blend", layer.blend);
    if (kind != "tile" && kind != "object") {
        throw std::runtime_error("A layer built in code has the kind \"tile\" or \"object\".");
    }

    layer.kind = kind == "tile" ? haylen::tiled::Layer2D::Kind::Tile : haylen::tiled::Layer2D::Kind::Object;
    map.addLayer(std::move(layer));
    return 0;
}

haylen::tiled::Map2D::GridOptions MapBuilder2DBinding::readGridOptions(lua_State* L, int index) {
    haylen::tiled::Map2D::GridOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kGridFields})) {
        fields->read("firstGid", options.firstGid);
    }

    return options;
}

int MapBuilder2DBinding::removeLayer(lua_State* L) {
    lua::Userdata::check<haylen::tiled::Map2D>(L, 1).removeLayer(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

// Fills cells with `map:fill(layer, column, row, grid[, {firstGid = 1}])`, where the column and the row count from 0 like the cells of the map.
int MapBuilder2DBinding::fill(lua_State* L) {
    haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    const haylen::spatial2d::CellGrid2D& grid = lua::Userdata::check<haylen::spatial2d::CellGrid2D>(L, 5);
    map.fill(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4), grid, readGridOptions(L, 6));
    return 0;
}

std::optional<std::uint64_t> MapBuilder2DBinding::readSeed(lua_State* L, int index) {
    std::optional<std::uint64_t> seed;
    if (!lua_isnoneornil(L, index)) {
        luaL_checktype(L, index, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, index, kSeedFields, {}, [L, &seed](std::string_view key) {
            lua::Table::readValue(L, key, seed.emplace());
        });
        // clang-format on
    }

    return seed;
}

// Applies loaded automapping rules with `automap(rules, {seed})`, and returns how many times rules matched. Without a seed the random outputs differ from call to call.
int MapBuilder2DBinding::automap(lua_State* L) {
    haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    const haylen::tiled::AutoMapper2D& rules = lua::Userdata::check<haylen::tiled::AutoMapper2D>(L, 2);
    const std::optional<std::uint64_t> seed = readSeed(L, 3);
    haylen::math::Random random(seed.value_or(std::random_device{}()));
    lua::Stack::push(L, static_cast<lua_Integer>(rules.apply(map, random).matches));
    return 1;
}

// Paints a cell with `map:paintTerrain(layer, wangSet, column, row, color, {seed})`.
int MapBuilder2DBinding::paintTerrain(lua_State* L) {
    haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    const haylen::tiled::Map2D::PaintOptions options{.seed = readSeed(L, 7).value_or(0)};
    map.paintTerrain(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<std::string_view>(L, 3), lua::Stack::read<int>(L, 4), lua::Stack::read<int>(L, 5), lua::Stack::read<int>(L, 6), options);
    return 0;
}

int MapBuilder2DBinding::setChunk(lua_State* L) {
    haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    const haylen::spatial2d::CellGrid2D& grid = lua::Userdata::check<haylen::spatial2d::CellGrid2D>(L, 5);
    map.setChunk(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4), grid, readGridOptions(L, 6));
    return 0;
}

int MapBuilder2DBinding::removeChunk(lua_State* L) {
    lua::Userdata::check<haylen::tiled::Map2D>(L, 1).removeChunk(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4));
    return 0;
}

// Returns the Tiled JSON of the map as a table with `map:toJson(path)`, for a file at that package path, the path the map was loaded from by default.
int MapBuilder2DBinding::toJson(lua_State* L) {
    const haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    const std::string path = lua_isnoneornil(L, 2) ? map.path : lua::Stack::read<std::string>(L, 2);
    lua::JsonConverter::push(L, map.toJson(path));
    return 1;
}

} // namespace haylen::lua::tiled
