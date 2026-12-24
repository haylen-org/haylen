#pragma once

#include <array>
#include <string_view>

#include "3d/terrain/OwnedTerrainStream3D.hpp"

struct lua_State;

namespace haylen::lua::terrain3d {

// Installs the `TerrainStream3D` class of `haylen.terrain3d`, which loads the tiles of a large terrain from a source of the app or of a plugin.
class TerrainStream3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newStream` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"source", "maxJobs", "owner"};

    [[nodiscard]] static OwnedTerrainStream3D& check(lua_State* L);

    static int newStream(lua_State* L);
    static int update(lua_State* L);
    static int on(lua_State* L);
    static int destroy(lua_State* L);
    static int tiles(lua_State* L);
    static int pendingCount(lua_State* L);
    static int destroyed(lua_State* L);
};

} // namespace haylen::lua::terrain3d
