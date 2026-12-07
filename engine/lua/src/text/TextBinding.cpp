#include "text/TextBinding.hpp"

#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "text/LayoutBinding.hpp"

namespace haylen::lua::text {

int TextBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"layout", &lua::Binding::native<&LayoutBinding::layout>},
        {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void TextBinding::install(lua_State* L) {
    LayoutBinding::install(L);
    lua::Binding::preload(L, "haylen.text", &open);
}

} // namespace haylen::lua::text
