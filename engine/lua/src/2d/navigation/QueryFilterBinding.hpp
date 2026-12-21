#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "2d/navigation/ScriptedQueryFilter2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<lua::navigation2d::ScriptedQueryFilter2D> {
    static constexpr const char* kName = "haylen.NavQueryFilter2D";
    using Storage = lua::navigation2d::ScriptedQueryFilter2D;
};

} // namespace haylen::lua

namespace haylen::lua::navigation2d {

// Installs the `NavQueryFilter2D` class, the costs and exclusions of the areas of one navigation mesh, which `mesh:newFilter` makes from the names of its areas.
class QueryFilterBinding final {
  public:
    static constexpr std::array<std::string_view, 2> kFields{"costs", "excluded"};

    static void install(lua_State* L);

    // Makes a filter with `mesh:newFilter({costs = {water = 4}, excluded = {'door'}})`.
    static void create(lua_State* L, const haylen::navigation2d::NavMesh2D& mesh, int options);

  private:
    [[nodiscard]] static std::uint8_t checkArea(lua_State* L, const ScriptedQueryFilter2D& self, int index);
    static int cost(lua_State* L);
    static int excluded(lua_State* L);
};

} // namespace haylen::lua::navigation2d
