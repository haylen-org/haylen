#include "2d/graphics/Pointer2DBinding.hpp"

#include <lua.hpp>

#include "haylen/lua/2d/TypeConverter2D.hpp"

namespace haylen::lua::graphics2d {

void Pointer2DBinding::install(lua_State* L) {
    PointerBinding::install(L, "pointer2d");
}

} // namespace haylen::lua::graphics2d
