#include "3d/procedural/Procedural3DBinding.hpp"

#include <lua.hpp>

#include "3d/procedural/DistanceField3DBinding.hpp"
#include "haylen/lua/Binding.hpp"

namespace haylen::lua::procedural3d {

int Procedural3DBinding::open(lua_State* L) {
    lua_createtable(L, 0, 4);
    DistanceField3DBinding::addFunctions(L);
    return 1;
}

void Procedural3DBinding::install(lua_State* L) {
    DistanceField3DBinding::install(L);
    lua::Binding::preload(L, "haylen.procedural3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::procedural3d
