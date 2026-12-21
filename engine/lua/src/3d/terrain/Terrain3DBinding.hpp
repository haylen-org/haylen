#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/RayHit3D.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::terrain3d::Terrain3D> {
    static constexpr const char* kName = "haylen.Terrain3D";
    using Storage = std::shared_ptr<haylen::terrain3d::Terrain3D>;
};

template <> struct Type<haylen::terrain3d::Terrain3D::Edit> {
    static constexpr const char* kName = "haylen.TerrainEdit3D";
    using Storage = haylen::terrain3d::Terrain3D::Edit;
};

} // namespace haylen::lua

namespace haylen::lua::terrain3d {

// Installs `haylen.terrain3d` with the `Terrain3D` class and the edits of its brushes. Samples count from 0 along x and z like the coordinates of a grid, while paint layers and density maps count from 1 like a Lua array.
class Terrain3DBinding final {
  public:
    // What the bytes of `setHeights` hold: samples of 16 bits, whose 65535 reaches the height of the terrain, or floats of 32 bits in meters.
    enum class HeightFormat { Uint16, Float32 };

    static void install(lua_State* L);

    // Reads the options of a terrain from the table at the index.
    [[nodiscard]] static haylen::terrain3d::Terrain3D::Options readOptions(lua_State* L, int index);

    // Reads `{lodDistance}` at the index, which may be absent.
    [[nodiscard]] static haylen::terrain3d::TerrainLod3D::Options readLodOptions(lua_State* L, int index);

    // Pushes the chunks as a list of `{tile, level, column, row, stitches, bounds, revision, origin}`, where `tile` is the place of the tile as `{column, row}`.
    static void pushChunks(lua_State* L, std::span<const haylen::terrain3d::TerrainLod3D::Tile> tiles, std::span<const haylen::terrain3d::TerrainLod3D::Chunk> chunks);

    // Reads a chunk table that `selectChunks` returned and finds its tile in the list.
    [[nodiscard]] static haylen::terrain3d::TerrainLod3D::Chunk readChunk(lua_State* L, int index, std::span<const haylen::terrain3d::TerrainLod3D::Tile> tiles);

    // Pushes a hit as `{point, normal, distance, fraction}`, or `nil` without one.
    static void pushHit(lua_State* L, const std::optional<haylen::math::RayHit3D>& hit);

    // Pushes the mesh of a chunk on the GPU as a `Mesh3D`.
    static void pushChunkMesh(lua_State* L, std::span<const haylen::terrain3d::TerrainLod3D::Tile> tiles, const haylen::terrain3d::TerrainLod3D::Chunk& chunk);

  private:
    static constexpr std::array<std::string_view, 7> kOptionFields{"resolution", "size", "height", "position", "chunkCells", "layers", "densityMaps"};
    static constexpr std::array<std::string_view, 1> kLodFields{"lodDistance"};
    static constexpr std::array<std::string_view, 1> kHeightFields{"format"};
    static constexpr std::array<std::string_view, 7> kBrushFields{"kind", "center", "radius", "strength", "falloff", "target", "layer"};
    static constexpr std::array<std::string_view, 8> kScatterFields{"map", "spacing", "seed", "region", "minScale", "maxScale", "maxSlope", "alignToNormal"};
    static constexpr std::array<std::string_view, 1> kAreaFields{"area"};
    static constexpr std::size_t kInstanceFloats = 8;

    static int open(lua_State* L);
    static int newTerrain(lua_State* L);

    // Reads a layer or a density map that counts from 1 and returns it counted from 0.
    [[nodiscard]] static int readLayer(lua_State* L, int index);

    static int setHeights(lua_State* L);
    static int getHeights(lua_State* L);
    static int sample(lua_State* L);
    static int setSample(lua_State* L);
    static int setHole(lua_State* L);
    static int isHole(lua_State* L);
    static int heightAt(lua_State* L);
    static int normalAt(lua_State* L);
    static int raycast(lua_State* L);
    static int applyBrush(lua_State* L);
    static int undo(lua_State* L);
    static int weight(lua_State* L);
    static int density(lua_State* L);
    static int setDensity(lua_State* L);
    static int sampleDensity(lua_State* L);
    static int selectChunks(lua_State* L);
    static int newChunkMesh(lua_State* L);
    static int newCollisionShape(lua_State* L);
    static int addTo(lua_State* L);
    static int scatter(lua_State* L);

    static int resolution(lua_State* L);
    static int size(lua_State* L);
    static int maxHeight(lua_State* L);
    static int position(lua_State* L);
    static int spacing(lua_State* L);
    static int chunkCells(lua_State* L);
    static int layers(lua_State* L);
    static int densityMaps(lua_State* L);
    static int bounds(lua_State* L);
    static int revision(lua_State* L);
    static int holeCount(lua_State* L);
    static int levelCount(lua_State* L);

    static int editColumn(lua_State* L);
    static int editRow(lua_State* L);
    static int editColumns(lua_State* L);
    static int editRows(lua_State* L);
};

} // namespace haylen::lua::terrain3d

namespace haylen::core {

template <> struct EnumNames<haylen::lua::terrain3d::Terrain3DBinding::HeightFormat> : EnumTable<haylen::lua::terrain3d::Terrain3DBinding::HeightFormat> {
    static constexpr std::array<Entry, 2> kNames{{{"uint16", Value::Uint16}, {"float32", Value::Float32}}};
};

} // namespace haylen::core
