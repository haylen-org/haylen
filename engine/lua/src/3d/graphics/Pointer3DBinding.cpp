#include "3d/graphics/Pointer3DBinding.hpp"

#include <lua.hpp>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

void Pointer3DBinding::setSpace(lua_State* L, const haylen::graphics3d::Pointer3D::Event& event) {
    if (event.hit) {
        RenderWorld3DBinding::setHit(L, *event.hit);
    }

    lua::Stack::push(L, event.ray);
    lua_setfield(L, -2, "ray");
}

void Pointer3DBinding::install(lua_State* L) {
    PointerBinding::install(L, "pointer3d");
}

} // namespace haylen::lua::graphics3d
