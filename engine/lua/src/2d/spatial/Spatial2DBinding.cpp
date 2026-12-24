#include "2d/spatial/Spatial2DBinding.hpp"

#include <lua.hpp>

#include <array>

#include "2d/spatial/CellGrid2DBinding.hpp"
#include "2d/spatial/OverlapWorld2DBinding.hpp"
#include "2d/spatial/SpatialIndex2DBinding.hpp"
#include "haylen/lua/Binding.hpp"

namespace haylen::lua::spatial2d {

int Spatial2DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    SpatialIndex2DBinding::addFunctions(L);
    CellGrid2DBinding::addFunctions(L);
    OverlapWorld2DBinding::addFunctions(L);
    return 1;
}

void Spatial2DBinding::install(lua_State* L) {
    SpatialIndex2DBinding::install(L);
    CellGrid2DBinding::install(L);
    OverlapWorld2DBinding::install(L);
    lua::Binding::preload(L, "haylen.spatial2d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::spatial2d
