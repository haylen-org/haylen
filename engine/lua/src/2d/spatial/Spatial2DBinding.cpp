#include "2d/spatial/Spatial2DBinding.hpp"

#include <lua.hpp>

#include <array>

#include "2d/spatial/GridBinding.hpp"
#include "2d/spatial/OverlapWorldBinding.hpp"
#include "2d/spatial/SpatialIndexBinding.hpp"
#include "haylen/lua/Binding.hpp"

namespace haylen::lua::spatial2d {

int Spatial2DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    SpatialIndexBinding::addFunctions(L);
    GridBinding::addFunctions(L);
    OverlapWorldBinding::addFunctions(L);
    return 1;
}

void Spatial2DBinding::install(lua_State* L) {
    SpatialIndexBinding::install(L);
    GridBinding::install(L);
    OverlapWorldBinding::install(L);
    lua::Binding::preload(L, "haylen.spatial2d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::spatial2d
