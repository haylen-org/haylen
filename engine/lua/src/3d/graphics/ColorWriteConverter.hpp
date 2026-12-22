#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

// The channels that a material writes cross into Lua as `{red, green, blue, alpha}`, each a boolean, and a channel that a table leaves out is written.
template <> struct Converter<haylen::graphics3d::Material3D::ColorWrite> {
    static constexpr std::array<std::string_view, 4> kFields{"red", "green", "blue", "alpha"};

    static void push(lua_State* L, const haylen::graphics3d::Material3D::ColorWrite& write) {
        lua_createtable(L, 0, static_cast<int>(kFields.size()));
        Stack::push(L, write.red);
        lua_setfield(L, -2, "red");
        Stack::push(L, write.green);
        lua_setfield(L, -2, "green");
        Stack::push(L, write.blue);
        lua_setfield(L, -2, "blue");
        Stack::push(L, write.alpha);
        lua_setfield(L, -2, "alpha");
    }

    static haylen::graphics3d::Material3D::ColorWrite read(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const Options fields(L, index, {kFields});
        haylen::graphics3d::Material3D::ColorWrite write;
        fields.read("red", write.red);
        fields.read("green", write.green);
        fields.read("blue", write.blue);
        fields.read("alpha", write.alpha);
        return write;
    }
};

} // namespace haylen::lua
