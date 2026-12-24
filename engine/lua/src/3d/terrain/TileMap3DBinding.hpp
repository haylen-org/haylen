#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/3d/terrain/TileMapBake3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::terrain3d::TileMap3D> {
    static constexpr const char* kName = "haylen.TileMap3D";
    using Storage = std::shared_ptr<haylen::terrain3d::TileMap3D>;
};

} // namespace haylen::lua

namespace haylen::lua::terrain3d {

// Installs the `TileMap3D` class of `haylen.terrain3d` and the functions of its orientations. Cells are vectors of whole numbers, as in `haylen.procedural3d`, and an orientation is the quarter turns of a tile and the side that its top points at.
class TileMap3DBinding final {
  public:
    static void addFunctions(lua_State* L);
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kMapFields{"tileset", "cellSize", "transform"};
    static constexpr std::array<std::string_view, 6> kRegionFields{"corner", "width", "height", "depth", "tiles", "orientations"};
    static constexpr std::array<std::string_view, 2> kBakeFields{"pieceCells", "lightmap"};

    // A piece of a bake as Lua gets it, whose mesh every coroutine that awaits the bake shares.
    struct Piece {
        std::shared_ptr<haylen::graphics3d::MeshData3D> mesh{};
        std::vector<haylen::graphics3d::Material3D> materials{};
        int lightmapWidth = 0;
        int lightmapHeight = 0;
    };

    static int newTileMap(lua_State* L);

    // `tileOrientation(rotation)` returns the turns and the side of the orientation nearest to a rotation, and `tileRotation([turns[, up]])` the rotation of one.
    static int tileOrientation(lua_State* L);
    static int tileRotation(lua_State* L);

    // `setTile(cell, tile[, turns[, up]])` and `fill(corner, opposite, tile[, turns[, up]])` take a number or a name, and nil or -1 for an empty cell, while `tileAt(cell)` returns the number, the turns and the side, -1 for an empty cell.
    static int setTile(lua_State* L);
    static int fill(lua_State* L);
    static int tileAt(lua_State* L);
    static int setTiles(lua_State* L);
    static int clear(lua_State* L);

    // `readCells({corner, width, height, depth})` returns the region with the lists `tiles` and `orientations`, which `writeCells` takes.
    static int readCells(lua_State* L);
    static int writeCells(lua_State* L);

    // `cellAt(point)`, `centerOf(cell)` and `placement(cell[, turns[, up]])`.
    static int cellAt(lua_State* L);
    static int centerOf(lua_State* L);
    static int placement(lua_State* L);

    // `raycast(ray)` returns `{cell, side, neighbor, point, normal, distance, fraction}` or nil.
    static int raycast(lua_State* L);
    static int addTo(lua_State* L);
    static int save(lua_State* L);
    static int restore(lua_State* L);

    // `bake([{pieceCells, lightmap = {resolution, padding}}])` returns a list of `{mesh, materials}`, and `bakeAsync` a promise of it.
    static int bake(lua_State* L);
    static int bakeAsync(lua_State* L);

    static int getTileset(lua_State* L);
    static int getCellSize(lua_State* L);
    static int getTransform(lua_State* L);
    static int setTransform(lua_State* L);
    static int getTileCount(lua_State* L);
    static int getExtent(lua_State* L);
    static int getRevision(lua_State* L);

    // Reads the turns at index and the side after them, which may both be absent.
    [[nodiscard]] static haylen::terrain3d::TileOrientation3D readOrientation(lua_State* L, int index);
    [[nodiscard]] static haylen::terrain3d::TileMap3D::Tile readTile(lua_State* L, int index, const haylen::terrain3d::TileMap3D& map);
    [[nodiscard]] static haylen::terrain3d::TileMap3D::Region readRegion(lua_State* L, const lua::Options& fields);
    [[nodiscard]] static haylen::terrain3d::TileMapBake3D makeBake(lua_State* L, std::span<const std::string_view> extra);
    [[nodiscard]] static std::vector<Piece> run(const haylen::terrain3d::TileMapBake3D& bake);
    static void pushPieces(lua_State* L, const std::vector<Piece>& pieces);
};

} // namespace haylen::lua::terrain3d
