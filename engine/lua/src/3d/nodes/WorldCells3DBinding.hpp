#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "3d/nodes/OwnedWorldCells3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/nodes/Prefab.hpp"

struct lua_State;

namespace haylen::lua::nodes3d {

// Installs the `WorldCells3D` class of `haylen.nodes3d`: the cells of a world that load and leave with the distance of the viewers that a script gives them.
class WorldCells3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes the cells of a world with `newWorldCells(world[, {loadDistance, farDistance, unloadMargin, maxLoads, retryDelay, fadeDuration, parent, owner}])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 8> kOptionFields{"loadDistance", "farDistance", "unloadMargin", "maxLoads", "retryDelay", "fadeDuration", "parent", "owner"};
    static constexpr std::array<std::string_view, 10> kCellFields{"name", "prefab", "farPrefab", "position", "rotation", "bounds", "overrides", "group", "loadDistance", "farScreenSize"};

    [[nodiscard]] static OwnedWorldCells3D& check(lua_State* L);

    // Reads a prefab, or the path of a file that builds nodes, or null for a missing field.
    [[nodiscard]] static std::shared_ptr<const haylen::nodes::Prefab> readPrefab(lua_State* L, const lua::Options& fields, const char* field);

    // Whether the value at the index is a list of viewers instead of one.
    [[nodiscard]] static bool isList(lua_State* L, int index);

    // Updates the cells for the viewer or the list of viewers at the index 2.
    static void updateCells(lua_State* L, OwnedWorldCells3D& owned, float deltaSeconds);

    static int add(lua_State* L);
    static int remove(lua_State* L);
    static int contains(lua_State* L);
    static int names(lua_State* L);
    static int state(lua_State* L);
    static int node(lua_State* L);
    static int overrides(lua_State* L);
    static int setOverrides(lua_State* L);
    static int saveOverrides(lua_State* L);
    static int count(lua_State* L);
    static int update(lua_State* L);
    static int loadAsync(lua_State* L);
    static int on(lua_State* L);
    static int destroy(lua_State* L);
    static int root(lua_State* L);
    static int cellCount(lua_State* L);
    static int progress(lua_State* L);
    static int destroyed(lua_State* L);
    template <auto Member> static int getOption(lua_State* L);
    template <auto Member> static int setOption(lua_State* L);
};

} // namespace haylen::lua::nodes3d
