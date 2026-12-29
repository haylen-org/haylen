#pragma once

#include <array>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Explosion2D.hpp"

struct lua_State;

namespace haylen::physics2d {
class Terrain2D;
}

namespace haylen::lua::physics2d {

// Installs the `Terrain2D` class of `haylen.physics2d` with explosions and fractures, which carve and break the bodies of a world.
class Destruction2DBinding final {
  public:
    static void install(lua_State* L);

    // Sets `fracture` and `splitPolygon` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // The methods `world:addTerrain` and `world:explode`, which take the world at index 1.
    static int addTerrain(lua_State* L);
    static int explode(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 9> kTerrainFields{"columns", "rows", "cellSize", "position", "chunkSize", "simplifyTolerance", "category", "mask", "group"};
    static constexpr std::array<std::string_view, 6> kExplosionFields{"center", "radius", "impulse", "falloff", "occlusion", "mask"};
    static constexpr std::array<std::string_view, 4> kFractureFields{"pieces", "impact", "seed", "minPieceArea"};

    [[nodiscard]] static haylen::physics2d::Terrain2D& checkTerrain(lua_State* L);

    // Reads the fields of an explosion table over the given options.
    [[nodiscard]] static haylen::physics2d::Explosion2D::Options readExplosion(lua_State* L, int index, haylen::physics2d::Explosion2D::Options options);
    // Pushes `{body, point, impulse}` for each hit, with bodies of the Lua world at `worldIndex`.
    static void pushHits(lua_State* L, int worldIndex, const std::vector<haylen::physics2d::Explosion2D::Hit>& hits);

    static int terrainGetSamples(lua_State* L);
    static int terrainSetSamples(lua_State* L);
    static int terrainSample(lua_State* L);
    static int terrainIsSolid(lua_State* L);
    static int terrainFill(lua_State* L);
    static int terrainCarve(lua_State* L);
    static int terrainFillPolygon(lua_State* L);
    static int terrainCarvePolygon(lua_State* L);
    static int terrainExplode(lua_State* L);
    static int terrainUpdate(lua_State* L);
    static int terrainOutlines(lua_State* L);
    static int terrainBodies(lua_State* L);
    static int terrainColumns(lua_State* L);
    static int terrainRows(lua_State* L);
    static int terrainCellSize(lua_State* L);
    static int terrainBounds(lua_State* L);
    static int terrainChunkCount(lua_State* L);
    static int terrainDirtyChunkCount(lua_State* L);

    static int fracture(lua_State* L);
    static int splitPolygon(lua_State* L);
};

} // namespace haylen::lua::physics2d
