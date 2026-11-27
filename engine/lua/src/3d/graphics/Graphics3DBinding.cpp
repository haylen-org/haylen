#include "3d/graphics/Graphics3DBinding.hpp"

#include <lua.hpp>

#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "haylen/lua/Binding.hpp"

namespace haylen::lua::graphics3d {

int Graphics3DBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"newCamera", &lua::Binding::native<&Camera3DBinding::create>},
        {"newMesh", &lua::Binding::native<&Mesh3DBinding::create>},
        {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void Graphics3DBinding::install(lua_State* L) {
    Camera3DBinding::install(L);
    Mesh3DBinding::install(L);
    lua::Binding::preload(L, "haylen.graphics3d", &open);
}

} // namespace haylen::lua::graphics3d
