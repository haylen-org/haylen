#pragma once

struct lua_State;

namespace haylen::terrain3d {
class Terrain3DPlugin;
}

namespace haylen::lua::terrain3d {

// Installs the functions of `haylen.terrain3d` that work on the `terrain3d` and `tileMap3d` components of 3D nodes.
class TerrainComponent3DBinding final {
  public:
    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    [[nodiscard]] static haylen::terrain3d::Terrain3DPlugin& getPlugin(lua_State* L);

    // `setTerrain(component, terrain)`, `setTiles(component, tiles)` where nil takes the ground away, and `setMaterial(component, material)`.
    static int setTerrain(lua_State* L);
    static int setTiles(lua_State* L);
    static int setMaterial(lua_State* L);

    // `setTileMap(component, map)`, where nil takes the map away, and `tileMap(component)`, which returns nil without one.
    static int setTileMap(lua_State* L);
    static int getTileMap(lua_State* L);

    // `terrain(component)`, `tiles(component)` and `material(component)` return nil for what the component does not have.
    static int getTerrain(lua_State* L);
    static int getTiles(lua_State* L);
    static int getMaterial(lua_State* L);

    // `bodies(component)` returns the list of the static bodies of the colliders.
    static int getBodies(lua_State* L);
};

} // namespace haylen::lua::terrain3d
