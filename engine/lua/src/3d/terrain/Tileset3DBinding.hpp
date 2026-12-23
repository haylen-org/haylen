#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

class Options;

template <> struct Type<haylen::terrain3d::Tileset3D> {
    static constexpr const char* kName = "haylen.Tileset3D";
    using Storage = std::shared_ptr<haylen::terrain3d::Tileset3D>;
};

} // namespace haylen::lua

namespace haylen::lua::terrain3d {

// Installs the `Tileset3D` class of `haylen.terrain3d`, the library of tiles of tile maps. Tiles count from 0 like those of `TileGrid3D`, whose cells name the same numbers.
class Tileset3DBinding final {
  public:
    static void addFunctions(lua_State* L);
    static void install(lua_State* L);

    // Reads the tile at index, a number or a name of the tileset, and `kEmpty` for nil and for -1.
    [[nodiscard]] static std::int32_t readTile(lua_State* L, int index, const haylen::terrain3d::Tileset3D& tileset);

  private:
    static constexpr std::array<std::string_view, 6> kValueFields{"castsShadows", "collider", "friction", "restitution", "navigable", "area"};
    static constexpr std::array<std::string_view, 10> kTileFields{"name", "transform", "mesh", "materials", "colliderMesh", "navigationMesh", "model", "node", "colliderNode", "navigationNode"};

    // `newTileset([tiles])` takes a list of the tables of `addTile`.
    static int newTileset(lua_State* L);

    // `addTile(options)` returns the number of the tile, and `setTile(tile, options)` replaces one.
    static int addTile(lua_State* L);
    static int setTile(lua_State* L);

    // `addModel(model[, values])` adds a tile for each node of a model that draws a mesh.
    static int addModel(lua_State* L);

    // `tile(tile)` returns a table that `setTile` takes back, and `findTile(name)` the number of a name or nil.
    static int getTile(lua_State* L);
    static int findTile(lua_State* L);
    static int getTileCount(lua_State* L);
    static int getRevision(lua_State* L);

    [[nodiscard]] static haylen::terrain3d::Tileset3D::Tile readOptions(lua_State* L, int index);

    // Reads what `addModel` takes for every tile of a model too.
    static void readValues(const lua::Options& fields, haylen::terrain3d::Tileset3D::Tile& tile);

    // Takes the mesh, the materials and the place of a tile, and the shapes that it collides with and carries walkers with, from the nodes of a model.
    static void readModel(const lua::Options& fields, const haylen::graphics3d::Model3D& model, haylen::terrain3d::Tileset3D::Tile& tile);

    // Copies the data of a field, so a script that changes it later leaves the tile as it is.
    [[nodiscard]] static std::shared_ptr<const haylen::graphics3d::MeshData3D> readMesh(lua_State* L, const lua::Options& fields, const char* field);
    static void pushMesh(lua_State* L, const std::shared_ptr<const haylen::graphics3d::MeshData3D>& mesh, const char* field);
    static void pushTile(lua_State* L, const haylen::terrain3d::Tileset3D::Tile& tile);
};

} // namespace haylen::lua::terrain3d
