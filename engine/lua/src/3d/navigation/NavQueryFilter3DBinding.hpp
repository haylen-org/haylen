#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "3d/navigation/ScriptedNavQueryFilter3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavQueryFilter3D.hpp"
#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<lua::navigation3d::ScriptedNavQueryFilter3D> {
    static constexpr const char* kName = "haylen.NavQueryFilter3D";
    using Storage = lua::navigation3d::ScriptedNavQueryFilter3D;
};

} // namespace haylen::lua

namespace haylen::lua::navigation3d {

// Installs the `NavQueryFilter3D` class, the costs and exclusions of the areas of one navigation mesh or volume, which `mesh:newFilter` and `volume:newFilter` make from the names of its areas.
class NavQueryFilter3DBinding final {
  public:
    static constexpr std::array<std::string_view, 2> kFields{"costs", "excluded"};

    static void install(lua_State* L);

    // Makes a filter with `mesh:newFilter({costs = {water = 4}, excluded = {'door'}})` or `volume:newFilter({excluded = {'water'}})`.
    static void create(lua_State* L, const haylen::navigation3d::NavMesh3D& mesh, int options);
    static void create(lua_State* L, const haylen::navigation3d::NavVolume3D& volume, int options);

  private:
    // Makes a filter for the areas, which `areaOf` numbers by their names.
    static void create(lua_State* L, const std::vector<std::string>& areas, haylen::core::FunctionRef<std::uint8_t(std::string_view)> areaOf, int options);

    [[nodiscard]] static std::uint8_t checkArea(lua_State* L, const ScriptedNavQueryFilter3D& self, int index);
    static int cost(lua_State* L);
    static int excluded(lua_State* L);
};

} // namespace haylen::lua::navigation3d
