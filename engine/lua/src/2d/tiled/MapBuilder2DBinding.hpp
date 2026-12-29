#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Properties2D.hpp"
#include "haylen/2d/tiled/WangSet2D.hpp"
#include "haylen/core/Json.hpp"

struct lua_State;

namespace haylen::lua::tiled {

// The functions of `haylen.tiled` that build maps at run time: `tiled.newMap` and the methods of `Map2D` that add and remove tilesets, layers and chunks, fill layers from grids, paint terrain and write the map as Tiled JSON.
class MapBuilder2DBinding final {
  public:
    static int newMap(lua_State* L);
    static int addTileset(lua_State* L);
    static int addLayer(lua_State* L);
    static int removeLayer(lua_State* L);
    static int fill(lua_State* L);
    static int paintTerrain(lua_State* L);
    static int automap(lua_State* L);
    static int setChunk(lua_State* L);
    static int removeChunk(lua_State* L);
    static int toJson(lua_State* L);

  private:
    [[nodiscard]] static haylen::tiled::WangSet2D::Color readWangColor(lua_State* L, int index);
    [[nodiscard]] static haylen::tiled::Properties2D readProperties(lua_State* L, int index);
    [[nodiscard]] static std::pair<std::string, haylen::core::Json> readPropertyValue(lua_State* L, int index);

    [[nodiscard]] static haylen::tiled::Map2D::GridOptions readGridOptions(lua_State* L, int index);

    // The option `seed` of the optional table at the index.
    [[nodiscard]] static std::optional<std::uint64_t> readSeed(lua_State* L, int index);

    static constexpr std::array<std::string_view, 11> kMapFields{"orientation", "renderOrder", "width", "height", "tileWidth", "tileHeight", "infinite", "staggerAxis", "staggerIndex", "hexSideLength", "backgroundColor"};
    static constexpr std::array<std::string_view, 15> kTilesetFields{"name", "image", "texture", "tileWidth", "tileHeight", "margin", "spacing", "tileCount", "filter", "wrap", "offsetX", "offsetY", "renderGridSize", "preserveAspect", "wangSets"};
    static constexpr std::array<std::string_view, 8> kWangSetFields{"name", "type", "kind", "tile", "colors", "tiles", "properties", "propertyTypes"};
    static constexpr std::array<std::string_view, 7> kWangColorFields{"name", "type", "color", "tile", "probability", "properties", "propertyTypes"};
    static constexpr std::array<std::string_view, 2> kWangTileFields{"tileId", "wangId"};
    static constexpr std::array<std::string_view, 1> kGridFields{"firstGid"};
    static constexpr std::array<std::string_view, 1> kSeedFields{"seed"};
    static constexpr std::array<std::string_view, 10> kLayerFields{"name", "kind", "visible", "opacity", "offsetX", "offsetY", "parallaxX", "parallaxY", "tint", "blend"};
};

} // namespace haylen::lua::tiled
