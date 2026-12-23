#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/terrain/TerrainTiles3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::terrain3d::TerrainTiles3D> {
    static constexpr const char* kName = "haylen.TerrainTiles3D";
    using Storage = std::shared_ptr<haylen::terrain3d::TerrainTiles3D>;
};

} // namespace haylen::lua

namespace haylen::lua::terrain3d {

// Installs the `TerrainTiles3D` class of `haylen.terrain3d`, which streams the tiles of a large terrain around a viewer.
class TerrainTiles3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newTiles` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"tile", "loadRadius", "unloadRadius"};

    static int newTiles(lua_State* L);
    [[nodiscard]] static haylen::terrain3d::TerrainTiles3D::Key readKey(lua_State* L, int index);
    static void pushKeys(lua_State* L, const std::vector<haylen::terrain3d::TerrainTiles3D::Key>& keys);

    static int update(lua_State* L);
    static int newTile(lua_State* L);
    static int place(lua_State* L);
    static int find(lua_State* L);
    static int isWanted(lua_State* L);
    static int heightAt(lua_State* L);
    static int normalAt(lua_State* L);
    static int raycast(lua_State* L);
    static int selectChunks(lua_State* L);
    static int newChunkMesh(lua_State* L);
    static int position(lua_State* L);
    static int setPosition(lua_State* L);
    static int tileCount(lua_State* L);
};

} // namespace haylen::lua::terrain3d
