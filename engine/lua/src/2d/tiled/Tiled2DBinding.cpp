#include "2d/tiled/Tiled2DBinding.hpp"

#include <array>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/tiled/MapBuilder2DBinding.hpp"
#include "2d/tiled/MapQuery2DBinding.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Object2D.hpp"
#include "haylen/2d/tiled/TiledWorld2D.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::tiled {

void Tiled2DBinding::setNumber(lua_State* L, const char* key, double value) {
    lua_pushnumber(L, value);
    lua_setfield(L, -2, key);
}

void Tiled2DBinding::setInteger(lua_State* L, const char* key, lua_Integer value) {
    lua_pushinteger(L, value);
    lua_setfield(L, -2, key);
}

void Tiled2DBinding::setString(lua_State* L, const char* key, std::string_view value) {
    lua::Stack::push(L, value);
    lua_setfield(L, -2, key);
}

void Tiled2DBinding::setBoolean(lua_State* L, const char* key, bool value) {
    lua_pushboolean(L, value ? 1 : 0);
    lua_setfield(L, -2, key);
}

void Tiled2DBinding::setOptionalColor(lua_State* L, const char* key, const std::optional<haylen::math::Color>& color) {
    if (color) {
        lua::Stack::push(L, *color);
        lua_setfield(L, -2, key);
    }
}

void Tiled2DBinding::pushPropertyValue(lua_State* L, std::string_view type, const haylen::core::Json& value) {
    if (type == "color") {
        if (const std::optional<haylen::math::Color> color = haylen::math::Color::parse(value.get<std::string>())) {
            lua::Stack::push(L, *color);
            return;
        }

        lua_pushnil(L);
        return;
    }

    if (type != "list") {
        lua::JsonConverter::push(L, value);
        return;
    }

    luaL_checkstack(L, LUA_MINSTACK, "the Tiled property lists are nested too deeply");
    lua_createtable(L, static_cast<int>(value.size()), 0);
    for (std::size_t index = 0; index < value.size(); ++index) {
        const haylen::core::Json& item = value[index];
        pushPropertyValue(L, item.value("type", std::string("string")), item.value("value", haylen::core::Json()));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void Tiled2DBinding::pushProperties(lua_State* L, const haylen::tiled::Properties2D& properties) {
    lua_createtable(L, 0, static_cast<int>(properties.getItems().size()));
    for (const haylen::tiled::Property2D& property : properties.getItems()) {
        pushPropertyValue(L, property.type, property.value);
        lua_setfield(L, -2, property.name.c_str());
    }
}

void Tiled2DBinding::pushPropertyTypes(lua_State* L, const haylen::tiled::Properties2D& properties) {
    lua_newtable(L);
    for (const haylen::tiled::Property2D& property : properties.getItems()) {
        if (!property.propertyType.empty()) {
            lua::Stack::push(L, property.propertyType);
            lua_setfield(L, -2, property.name.c_str());
        }
    }
}

void Tiled2DBinding::setProperties(lua_State* L, const haylen::tiled::Properties2D& properties) {
    pushProperties(L, properties);
    lua_setfield(L, -2, "properties");
    pushPropertyTypes(L, properties);
    lua_setfield(L, -2, "propertyTypes");
}

void Tiled2DBinding::pushPoints(lua_State* L, const std::vector<haylen::math::Vec2>& points) {
    lua_createtable(L, static_cast<int>(points.size()), 0);
    for (std::size_t index = 0; index < points.size(); ++index) {
        lua_createtable(L, 0, 2);
        setNumber(L, "x", points[index].x);
        setNumber(L, "y", points[index].y);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void Tiled2DBinding::pushObject(lua_State* L, const haylen::tiled::Object2D& object) {
    lua_createtable(L, 0, 16);
    setInteger(L, "id", object.id);
    setString(L, "name", object.name);
    setString(L, "type", object.type);
    setNumber(L, "x", object.position.x);
    setNumber(L, "y", object.position.y);
    setNumber(L, "width", object.size.x);
    setNumber(L, "height", object.size.y);
    setNumber(L, "rotation", object.rotation);
    setBoolean(L, "visible", object.visible);
    setNumber(L, "opacity", object.opacity);
    setString(L, "shape", haylen::core::EnumNames<haylen::tiled::Object2D::Shape>::name(object.shape));
    setInteger(L, "gid", object.gid);
    setString(L, "template", object.templatePath);
    pushPoints(L, object.points);
    lua_setfield(L, -2, "points");
    setProperties(L, object.properties);
    if (object.shape == haylen::tiled::Object2D::Shape::Text) {
        lua_createtable(L, 0, 12);
        setString(L, "text", object.text.text);
        setString(L, "fontFamily", object.text.fontFamily);
        setNumber(L, "pixelSize", object.text.pixelSize);
        setBoolean(L, "wrap", object.text.wrap);
        lua::Stack::push(L, object.text.color);
        lua_setfield(L, -2, "color");
        setBoolean(L, "bold", object.text.bold);
        setBoolean(L, "italic", object.text.italic);
        setBoolean(L, "underline", object.text.underline);
        setBoolean(L, "strikeout", object.text.strikeout);
        setBoolean(L, "kerning", object.text.kerning);
        setString(L, "horizontalAlign", haylen::core::EnumNames<haylen::tiled::Object2D::HorizontalAlign>::name(object.text.horizontalAlign));
        setString(L, "verticalAlign", haylen::core::EnumNames<haylen::tiled::Object2D::VerticalAlign>::name(object.text.verticalAlign));
        lua_setfield(L, -2, "text");
    }
}

void Tiled2DBinding::pushObjects(lua_State* L, const std::vector<haylen::tiled::Object2D>& objects) {
    lua_createtable(L, static_cast<int>(objects.size()), 0);
    for (std::size_t index = 0; index < objects.size(); ++index) {
        pushObject(L, objects[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

// Infinite maps store tile layers as chunks, each with its cell rectangle and its gids row by row.
void Tiled2DBinding::pushChunks(lua_State* L, const std::vector<haylen::tiled::Layer2D::Chunk>& chunks) {
    lua_createtable(L, static_cast<int>(chunks.size()), 0);
    for (std::size_t index = 0; index < chunks.size(); ++index) {
        const haylen::tiled::Layer2D::Chunk& chunk = chunks[index];
        lua_createtable(L, 0, 5);
        setInteger(L, "x", chunk.x);
        setInteger(L, "y", chunk.y);
        setInteger(L, "width", chunk.width);
        setInteger(L, "height", chunk.height);
        lua::Stack::push(L, chunk.gids);
        lua_setfield(L, -2, "gids");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void Tiled2DBinding::pushLayer(lua_State* L, const haylen::tiled::Layer2D& layer) {
    luaL_checkstack(L, LUA_MINSTACK, "the Tiled layer groups are nested too deeply");
    lua_createtable(L, 0, 20);
    setInteger(L, "id", layer.id);
    setString(L, "name", layer.name);
    setString(L, "type", layer.type);
    setString(L, "kind", haylen::core::EnumNames<haylen::tiled::Layer2D::Kind>::name(layer.kind));
    setBoolean(L, "visible", layer.visible);
    setNumber(L, "opacity", layer.opacity);
    setString(L, "blend", haylen::core::EnumNames<haylen::graphics::BlendMode::Type>::name(layer.blend));
    setNumber(L, "offsetX", layer.offset.x);
    setNumber(L, "offsetY", layer.offset.y);
    setNumber(L, "parallaxX", layer.parallax.x);
    setNumber(L, "parallaxY", layer.parallax.y);
    lua::Stack::push(L, layer.tint);
    lua_setfield(L, -2, "tint");
    setProperties(L, layer.properties);
    switch (layer.kind) {
    case haylen::tiled::Layer2D::Kind::Tile:
        setInteger(L, "width", layer.width);
        setInteger(L, "height", layer.height);
        pushChunks(L, layer.chunks);
        lua_setfield(L, -2, "chunks");
        lua_pushboolean(L, layer.infinite ? 1 : 0);
        lua_setfield(L, -2, "infinite");
        break;
    case haylen::tiled::Layer2D::Kind::Object:
        pushObjects(L, layer.objects);
        lua_setfield(L, -2, "objects");
        setBoolean(L, "indexDrawOrder", layer.indexDrawOrder);
        setOptionalColor(L, "color", layer.color);
        break;
    case haylen::tiled::Layer2D::Kind::Image:
        setString(L, "image", layer.image);
        setBoolean(L, "repeatX", layer.repeatX);
        setBoolean(L, "repeatY", layer.repeatY);
        lua::Stack::push(L, layer.imageSize);
        lua_setfield(L, -2, "imageSize");
        setOptionalColor(L, "transparentColor", layer.transparentColor);
        break;
    case haylen::tiled::Layer2D::Kind::Group:
        lua_createtable(L, static_cast<int>(layer.layers.size()), 0);
        for (std::size_t index = 0; index < layer.layers.size(); ++index) {
            pushLayer(L, layer.layers[index]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }

        lua_setfield(L, -2, "layers");
        break;
    }
}

void Tiled2DBinding::collectObjects(const std::vector<haylen::tiled::Layer2D>& layers, std::vector<haylen::tiled::Object2D>& objects) {
    for (const haylen::tiled::Layer2D& layer : layers) {
        objects.insert(objects.end(), layer.objects.begin(), layer.objects.end());
        collectObjects(layer.layers, objects);
    }
}

void Tiled2DBinding::pushTileset(lua_State* L, const haylen::tiled::Tileset2D& tileset, std::uint32_t firstGid) {
    lua_createtable(L, 0, 24);
    setString(L, "name", tileset.name);
    setString(L, "type", tileset.type);
    setString(L, "path", tileset.path);
    setInteger(L, "firstGid", firstGid);
    setNumber(L, "tileWidth", tileset.tileSize.x);
    setNumber(L, "tileHeight", tileset.tileSize.y);
    setInteger(L, "columns", tileset.columns);
    setInteger(L, "tileCount", tileset.tileCount);
    setInteger(L, "margin", tileset.margin);
    setInteger(L, "spacing", tileset.spacing);
    lua::Stack::push(L, tileset.tileOffset);
    lua_setfield(L, -2, "tileOffset");
    setString(L, "objectAlignment", haylen::core::EnumNames<haylen::tiled::Tileset2D::ObjectAlignment>::name(tileset.objectAlignment));
    setBoolean(L, "renderGridSize", tileset.renderGridSize);
    setBoolean(L, "preserveAspect", tileset.preserveAspect);
    lua_createtable(L, 0, 3);
    setString(L, "orientation", tileset.grid.isometric ? "isometric" : "orthogonal");
    setNumber(L, "width", tileset.grid.size.x);
    setNumber(L, "height", tileset.grid.size.y);
    lua_setfield(L, -2, "grid");
    lua_createtable(L, 0, 4);
    setBoolean(L, "flipHorizontal", tileset.transformations.flipHorizontal);
    setBoolean(L, "flipVertical", tileset.transformations.flipVertical);
    setBoolean(L, "rotate", tileset.transformations.rotate);
    setBoolean(L, "preferUntransformed", tileset.transformations.preferUntransformed);
    lua_setfield(L, -2, "transformations");
    setString(L, "image", tileset.image);
    lua::Stack::push(L, tileset.imageSize);
    lua_setfield(L, -2, "imageSize");
    setOptionalColor(L, "transparentColor", tileset.transparentColor);
    if (tileset.texture.isValid()) {
        lua::Stack::push(L, tileset.texture);
        lua_setfield(L, -2, "texture");
    }

    setProperties(L, tileset.properties);

    lua_createtable(L, static_cast<int>(tileset.wangSets.size()), 0);
    for (std::size_t index = 0; index < tileset.wangSets.size(); ++index) {
        const haylen::tiled::WangSet2D& set = tileset.wangSets[index];
        lua_createtable(L, 0, 8);
        setString(L, "name", set.name);
        setString(L, "type", set.type);
        setString(L, "kind", haylen::core::EnumNames<haylen::tiled::WangSet2D::Kind>::name(set.kind));
        setInteger(L, "tile", set.tile);
        setProperties(L, set.properties);
        lua_createtable(L, static_cast<int>(set.colors.size()), 0);
        for (std::size_t color = 0; color < set.colors.size(); ++color) {
            lua_createtable(L, 0, 7);
            setString(L, "name", set.colors[color].name);
            setString(L, "type", set.colors[color].type);
            lua::Stack::push(L, set.colors[color].color);
            lua_setfield(L, -2, "color");
            setInteger(L, "tile", set.colors[color].tile);
            setNumber(L, "probability", set.colors[color].probability);
            setProperties(L, set.colors[color].properties);
            lua_rawseti(L, -2, static_cast<lua_Integer>(color + 1));
        }

        lua_setfield(L, -2, "colors");
        lua_createtable(L, static_cast<int>(set.tiles.size()), 0);
        for (std::size_t tile = 0; tile < set.tiles.size(); ++tile) {
            lua_createtable(L, 0, 2);
            setInteger(L, "tileId", set.tiles[tile].tileId);
            lua_createtable(L, 8, 0);
            for (std::size_t corner = 0; corner < 8; ++corner) {
                lua_pushinteger(L, set.tiles[tile].wangId[corner]);
                lua_rawseti(L, -2, static_cast<lua_Integer>(corner + 1));
            }

            lua_setfield(L, -2, "wangId");
            lua_rawseti(L, -2, static_cast<lua_Integer>(tile + 1));
        }

        lua_setfield(L, -2, "tiles");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "wangSets");
}

haylen::tiled::Map2D& Tiled2DBinding::checkMap(lua_State* L) {
    return lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
}

int Tiled2DBinding::mapTile(lua_State* L) {
    lua::Stack::push(L, checkMap(L).getTile(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4)));
    return 1;
}

int Tiled2DBinding::mapSetTile(lua_State* L) {
    checkMap(L).setTile(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4), lua::Stack::read<std::uint32_t>(L, 5));
    return 0;
}

int Tiled2DBinding::mapSetLayerVisible(lua_State* L) {
    checkMap(L).setLayerVisible(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<bool>(L, 3));
    return 0;
}

int Tiled2DBinding::mapCellToWorld(lua_State* L) {
    const haylen::math::Vec2 position = checkMap(L).cellToWorld(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3));
    lua::Stack::push(L, position.x);
    lua::Stack::push(L, position.y);
    return 2;
}

int Tiled2DBinding::mapWorldToCell(lua_State* L) {
    const std::array<int, 2> cell = checkMap(L).worldToCell({lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)});
    lua::Stack::push(L, cell[0]);
    lua::Stack::push(L, cell[1]);
    return 2;
}

int Tiled2DBinding::mapObjectToWorld(lua_State* L) {
    const haylen::math::Vec2 position = checkMap(L).objectToWorld({lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)});
    lua::Stack::push(L, position.x);
    lua::Stack::push(L, position.y);
    return 2;
}

int Tiled2DBinding::mapLayer(lua_State* L) {
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const haylen::tiled::Layer2D* layer = checkMap(L).findLayer(name);
    if (layer == nullptr) {
        throw std::runtime_error(std::format("The map has no layer named \"{}\".", name));
    }

    pushLayer(L, *layer);
    return 1;
}

int Tiled2DBinding::mapLayers(lua_State* L) {
    const std::vector<haylen::tiled::Layer2D>& layers = checkMap(L).layers;
    lua_createtable(L, static_cast<int>(layers.size()), 0);
    for (std::size_t index = 0; index < layers.size(); ++index) {
        pushLayer(L, layers[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Returns the objects of one layer, or of every object layer when no name is given.
int Tiled2DBinding::mapObjects(lua_State* L) {
    const haylen::tiled::Map2D& data = checkMap(L);
    if (lua_isnoneornil(L, 2)) {
        std::vector<haylen::tiled::Object2D> objects;
        collectObjects(data.layers, objects);
        pushObjects(L, objects);
        return 1;
    }

    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const haylen::tiled::Layer2D* layer = data.findLayer(name, haylen::tiled::Layer2D::Kind::Object);
    if (layer == nullptr) {
        throw std::runtime_error(std::format("The map has no object layer named \"{}\".", name));
    }

    pushObjects(L, layer->objects);
    return 1;
}

// Calls `factories[class](object)` for each object whose class has a factory, in one object layer with `spawn(factories, layer)` or in all of them, and returns the values the factories returned in map order. Spawned objects also carry their world position as `worldX` and `worldY`.
int Tiled2DBinding::mapSpawn(lua_State* L) {
    luaL_checktype(L, 2, LUA_TTABLE);
    const std::string_view layer = lua_isnoneornil(L, 3) ? std::string_view{} : lua::Stack::read<std::string_view>(L, 3);
    std::vector<std::pair<const haylen::tiled::Object2D*, haylen::math::Vec2>> objects;
    checkMap(L).forEachObject(layer, [&objects](const haylen::tiled::Object2D& object, haylen::math::Vec2 position) { objects.emplace_back(&object, position); });

    // The factories run Lua that may change the map, so every object becomes a table before the first factory runs.
    lua_createtable(L, static_cast<int>(objects.size()), 0);
    const int spawned = lua_gettop(L);
    for (std::size_t index = 0; index < objects.size(); ++index) {
        pushObject(L, *objects[index].first);
        setNumber(L, "worldX", objects[index].second.x);
        setNumber(L, "worldY", objects[index].second.y);
        lua_rawseti(L, spawned, static_cast<lua_Integer>(index + 1));
    }

    lua_newtable(L);
    const int results = lua_gettop(L);
    lua_Integer count = 0;
    const auto total = static_cast<lua_Integer>(objects.size());
    for (lua_Integer index = 1; index <= total; ++index) {
        lua_rawgeti(L, spawned, index);
        lua_getfield(L, -1, "type");
        lua_gettable(L, 2);
        if (lua_isnil(L, -1)) {
            lua_pop(L, 2);
            continue;
        }

        if (!lua_isfunction(L, -1)) {
            lua_getfield(L, -2, "type");
            throw std::runtime_error(std::format("The factory for the Tiled class \"{}\" is not a function.", luaL_tolstring(L, -1, nullptr)));
        }

        lua_insert(L, -2);
        lua_call(L, 1, 1);
        if (lua_isnil(L, -1)) {
            lua_pop(L, 1);
            continue;
        }

        lua_rawseti(L, results, ++count);
    }

    return 1;
}

// Describes a global tile id with its tileset, class, properties, animation and collision shapes, or returns `nil` for an empty cell or an id that no tileset holds.
int Tiled2DBinding::mapTileInfo(lua_State* L) {
    const haylen::tiled::Map2D& data = checkMap(L);
    const auto gid = lua::Stack::read<std::uint32_t>(L, 2);
    const haylen::tiled::Map2D::TilesetReference* reference = data.findTileset(gid);
    if (reference == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    const std::uint32_t localId = haylen::tiled::Map2D::tileId(gid) - reference->firstGid;
    const haylen::tiled::Tile2D* tile = reference->tileset->findTile(localId);
    lua_createtable(L, 0, 13);
    setInteger(L, "id", localId);
    setString(L, "tileset", reference->tileset->name);
    setBoolean(L, "flipHorizontal", (gid & haylen::tiled::Map2D::kFlipHorizontal) != 0);
    setBoolean(L, "flipVertical", (gid & haylen::tiled::Map2D::kFlipVertical) != 0);
    setBoolean(L, "flipDiagonal", (gid & haylen::tiled::Map2D::kFlipDiagonal) != 0);
    setBoolean(L, "rotateHexagonal", (gid & haylen::tiled::Map2D::kRotateHexagonal) != 0);
    lua::Stack::push(L, reference->tileset->getSource(localId));
    lua_setfield(L, -2, "source");
    setString(L, "type", tile != nullptr ? tile->type : std::string{});
    setString(L, "image", tile != nullptr ? tile->image : std::string{});
    setNumber(L, "probability", tile != nullptr ? tile->probability : 1.0F);
    setProperties(L, tile != nullptr ? tile->properties : haylen::tiled::Properties2D{});
    pushObjects(L, tile != nullptr ? tile->collision : std::vector<haylen::tiled::Object2D>{});
    lua_setfield(L, -2, "collision");
    lua_createtable(L, 0, 0);
    if (tile != nullptr) {
        for (std::size_t index = 0; index < tile->animation.size(); ++index) {
            lua_createtable(L, 0, 2);
            setInteger(L, "tileId", tile->animation[index].tileId);
            setNumber(L, "duration", tile->animation[index].duration);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }
    }

    lua_setfield(L, -2, "animation");
    return 1;
}

int Tiled2DBinding::mapTilesets(lua_State* L) {
    const std::vector<haylen::tiled::Map2D::TilesetReference>& tilesets = checkMap(L).tilesets;
    lua_createtable(L, static_cast<int>(tilesets.size()), 0);
    for (std::size_t index = 0; index < tilesets.size(); ++index) {
        pushTileset(L, *tilesets[index].tileset, tilesets[index].firstGid);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Lists what changed since a revision with `map:changesSince(revision)` as `{revision, kind, layer, x, y, width, height}` tables in the order of the edits, where `layer` is the id of the layer and the cells of a change of the kind `cells` lie in the rectangle. Returns `nil` when the map no longer keeps every change since then, so whatever follows the map reads all of it again.
int Tiled2DBinding::mapChangesSince(lua_State* L) {
    const std::optional<std::span<const haylen::tiled::Map2D::Change>> changes = checkMap(L).getChangesSince(lua::Stack::read<std::uint64_t>(L, 2));
    if (!changes) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, static_cast<int>(changes->size()), 0);
    for (std::size_t index = 0; index < changes->size(); ++index) {
        const haylen::tiled::Map2D::Change& change = (*changes)[index];
        lua_createtable(L, 0, 7);
        setInteger(L, "revision", static_cast<lua_Integer>(change.revision));
        setString(L, "kind", haylen::core::EnumNames<haylen::tiled::Map2D::Change::Kind>::name(change.kind));
        setInteger(L, "layer", change.layer);
        setInteger(L, "x", change.column);
        setInteger(L, "y", change.row);
        setInteger(L, "width", change.width);
        setInteger(L, "height", change.height);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Tiled2DBinding::mapRevision(lua_State* L) {
    lua::Stack::push(L, checkMap(L).getRevision());
    return 1;
}

int Tiled2DBinding::mapWidth(lua_State* L) {
    lua::Stack::push(L, checkMap(L).width);
    return 1;
}

int Tiled2DBinding::mapHeight(lua_State* L) {
    lua::Stack::push(L, checkMap(L).height);
    return 1;
}

int Tiled2DBinding::mapTileWidth(lua_State* L) {
    lua::Stack::push(L, checkMap(L).tileSize.x);
    return 1;
}

int Tiled2DBinding::mapTileHeight(lua_State* L) {
    lua::Stack::push(L, checkMap(L).tileSize.y);
    return 1;
}

int Tiled2DBinding::mapPixelBounds(lua_State* L) {
    lua::Stack::push(L, checkMap(L).getPixelBounds());
    return 1;
}

int Tiled2DBinding::mapSkewX(lua_State* L) {
    lua::Stack::push(L, checkMap(L).skew.x);
    return 1;
}

int Tiled2DBinding::mapSkewY(lua_State* L) {
    lua::Stack::push(L, checkMap(L).skew.y);
    return 1;
}

int Tiled2DBinding::mapOrientation(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::tiled::Map2D::Orientation>::name(checkMap(L).orientation));
    return 1;
}

int Tiled2DBinding::mapBackgroundColor(lua_State* L) {
    const std::optional<haylen::math::Color>& color = checkMap(L).backgroundColor;
    if (!color) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *color);
    return 1;
}

int Tiled2DBinding::mapType(lua_State* L) {
    lua::Stack::push(L, checkMap(L).type);
    return 1;
}

int Tiled2DBinding::mapProperties(lua_State* L) {
    pushProperties(L, checkMap(L).properties);
    return 1;
}

int Tiled2DBinding::mapPropertyTypes(lua_State* L) {
    pushPropertyTypes(L, checkMap(L).properties);
    return 1;
}

int Tiled2DBinding::mapInfinite(lua_State* L) {
    lua::Stack::push(L, checkMap(L).infinite);
    return 1;
}

int Tiled2DBinding::mapRenderOrder(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::tiled::Map2D::RenderOrder>::name(checkMap(L).renderOrder));
    return 1;
}

int Tiled2DBinding::mapHexSideLength(lua_State* L) {
    lua::Stack::push(L, checkMap(L).hexSideLength);
    return 1;
}

int Tiled2DBinding::mapStaggerAxis(lua_State* L) {
    lua::Stack::push(L, checkMap(L).staggerAxis);
    return 1;
}

int Tiled2DBinding::mapStaggerIndex(lua_State* L) {
    lua::Stack::push(L, checkMap(L).staggerIndex);
    return 1;
}

int Tiled2DBinding::mapParallaxOrigin(lua_State* L) {
    lua::Stack::push(L, checkMap(L).parallaxOrigin);
    return 1;
}

int Tiled2DBinding::mapPath(lua_State* L) {
    lua::Stack::push(L, checkMap(L).path);
    return 1;
}

int Tiled2DBinding::assetPath(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const haylen::tiled::Map2D>(L, 1).path);
    return 1;
}

int Tiled2DBinding::tileId(lua_State* L) {
    lua::Stack::push(L, haylen::tiled::Map2D::tileId(lua::Stack::read<std::uint32_t>(L, 1)));
    return 1;
}

int Tiled2DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newMap", &lua::Binding::native<&MapBuilder2DBinding::newMap>},
        {"tileId", &lua::Binding::native<&tileId>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    const auto flags = std::to_array<std::pair<const char*, std::uint32_t>>({{"flipHorizontal", haylen::tiled::Map2D::kFlipHorizontal}, {"flipVertical", haylen::tiled::Map2D::kFlipVertical}, {"flipDiagonal", haylen::tiled::Map2D::kFlipDiagonal}, {"rotateHexagonal", haylen::tiled::Map2D::kRotateHexagonal}, {"flagMask", haylen::tiled::Map2D::kFlagMask}});
    for (const auto& [name, value] : flags) {
        lua::Stack::push(L, value);
        lua_setfield(L, -2, name);
    }

    return 1;
}

void Tiled2DBinding::pushMap(lua_State* L, std::shared_ptr<const haylen::tiled::Map2D> data) {
    lua::Userdata::emplace<const haylen::tiled::Map2D>(L, std::move(data));
}

void Tiled2DBinding::pushAutoMapper(lua_State* L, std::shared_ptr<haylen::tiled::AutoMapper2D> mapper) {
    lua::Userdata::emplace<haylen::tiled::AutoMapper2D>(L, std::move(mapper));
}

int Tiled2DBinding::autoMapperRuleMaps(lua_State* L) {
    const std::vector<haylen::tiled::AutoMapper2D::RuleMap>& ruleMaps = lua::Userdata::check<haylen::tiled::AutoMapper2D>(L, 1).getRuleMaps();
    lua_createtable(L, static_cast<int>(ruleMaps.size()), 0);
    for (std::size_t index = 0; index < ruleMaps.size(); ++index) {
        lua_createtable(L, 0, 2);
        setString(L, "path", ruleMaps[index].map->path);
        setString(L, "filter", ruleMaps[index].filter);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void Tiled2DBinding::pushWorld(lua_State* L, const haylen::tiled::TiledWorld2D& world) {
    lua_createtable(L, static_cast<int>(world.maps.size()), 0);
    for (std::size_t index = 0; index < world.maps.size(); ++index) {
        const haylen::tiled::TiledWorld2D::Placement& placement = world.maps[index];
        lua_createtable(L, 0, 5);
        setString(L, "path", placement.path);
        setNumber(L, "x", placement.bounds.x);
        setNumber(L, "y", placement.bounds.y);
        setNumber(L, "width", placement.bounds.width);
        setNumber(L, "height", placement.bounds.height);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void Tiled2DBinding::install(lua_State* L) {
    lua::ClassBuilder<const haylen::tiled::Map2D>(L).property("path", &lua::Binding::native<&assetPath>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<const haylen::tiled::Map2D>>).install();
    lua::ClassBuilder<haylen::tiled::AutoMapper2D>(L).property("ruleMaps", &lua::Binding::native<&autoMapperRuleMaps>).install();

    lua::ClassBuilder<haylen::tiled::Map2D>(L).function("addTileset", &lua::Binding::native<&MapBuilder2DBinding::addTileset>).function("addLayer", &lua::Binding::native<&MapBuilder2DBinding::addLayer>).function("removeLayer", &lua::Binding::native<&MapBuilder2DBinding::removeLayer>).function("fill", &lua::Binding::native<&MapBuilder2DBinding::fill>).function("paintTerrain", &lua::Binding::native<&MapBuilder2DBinding::paintTerrain>).function("automap", &lua::Binding::native<&MapBuilder2DBinding::automap>).function("setChunk", &lua::Binding::native<&MapBuilder2DBinding::setChunk>).function("removeChunk", &lua::Binding::native<&MapBuilder2DBinding::removeChunk>).function("toJson", &lua::Binding::native<&MapBuilder2DBinding::toJson>).function("tile", &lua::Binding::native<&mapTile>).function("setTile", &lua::Binding::native<&mapSetTile>).function("setLayerVisible", &lua::Binding::native<&mapSetLayerVisible>).function("cellToWorld", &lua::Binding::native<&mapCellToWorld>).function("worldToCell", &lua::Binding::native<&mapWorldToCell>).function("objectToWorld", &lua::Binding::native<&mapObjectToWorld>).function("layer", &lua::Binding::native<&mapLayer>).function("layers", &lua::Binding::native<&mapLayers>).function("objects", &lua::Binding::native<&mapObjects>).function("spawn", &lua::Binding::native<&mapSpawn>).function("tileInfo", &lua::Binding::native<&mapTileInfo>).function("tilesets", &lua::Binding::native<&mapTilesets>).function("changesSince", &lua::Binding::native<&mapChangesSince>).function("raycastTiles", &lua::Binding::native<&MapQuery2DBinding::raycastTiles>).function("raycastObjects", &lua::Binding::native<&MapQuery2DBinding::raycastObjects>).function("objectOutlines", &lua::Binding::native<&MapQuery2DBinding::objectOutlines>).property("width", &lua::Binding::native<&mapWidth>).property("height", &lua::Binding::native<&mapHeight>).property("tileWidth", &lua::Binding::native<&mapTileWidth>).property("tileHeight", &lua::Binding::native<&mapTileHeight>).property("pixelBounds", &lua::Binding::native<&mapPixelBounds>).property("orientation", &lua::Binding::native<&mapOrientation>).property("skewX", &lua::Binding::native<&mapSkewX>).property("skewY", &lua::Binding::native<&mapSkewY>).property("backgroundColor", &lua::Binding::native<&mapBackgroundColor>).property("type", &lua::Binding::native<&mapType>).property("properties", &lua::Binding::native<&mapProperties>).property("propertyTypes", &lua::Binding::native<&mapPropertyTypes>).property("infinite", &lua::Binding::native<&mapInfinite>).property("renderOrder", &lua::Binding::native<&mapRenderOrder>).property("hexSideLength", &lua::Binding::native<&mapHexSideLength>).property("staggerAxis", &lua::Binding::native<&mapStaggerAxis>).property("staggerIndex", &lua::Binding::native<&mapStaggerIndex>).property("parallaxOrigin", &lua::Binding::native<&mapParallaxOrigin>).property("path", &lua::Binding::native<&mapPath>).property("revision", &lua::Binding::native<&mapRevision>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::tiled::Map2D>>).install();

    lua::Binding::preload(L, "haylen.tiled", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::tiled
