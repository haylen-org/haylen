#pragma once

#include <memory>

#include "haylen/lua/Type.hpp"
#include "haylen/nodes/Prefab.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::nodes::Prefab> {
    static constexpr const char* kName = "haylen.Prefab";
    using Storage = std::shared_ptr<haylen::nodes::Prefab>;
};

} // namespace haylen::lua

namespace haylen::lua::nodes {

// Installs `haylen.nodes`, the part of the nodes that no dimension owns: the `World` class with the worlds made in code, the `Prefab` class, prefabs made in code and the list of the registered component types.
class NodesBinding final {
  public:
    static void install(lua_State* L);

    // Pushes a prefab, which the asset loader of `.prefab` files hands to Lua.
    static void pushPrefab(lua_State* L, std::shared_ptr<haylen::nodes::Prefab> prefab);
    [[nodiscard]] static const haylen::nodes::Prefab& checkPrefab(lua_State* L, int index);

  private:
    static int newPrefab(lua_State* L);
    static int prefabDescription(lua_State* L);
    static int prefabDimension(lua_State* L);
    static int setBuildBudget(lua_State* L);
    static int buildBudget(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::nodes
