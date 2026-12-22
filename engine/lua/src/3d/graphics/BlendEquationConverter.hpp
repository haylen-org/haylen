#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

// The blend equation of a material crosses into Lua as `{colorOperation, sourceColor, destinationColor, alphaOperation, sourceAlpha, destinationAlpha}`, each field the name of an operation or a factor, and a field that a table leaves out keeps its default.
template <> struct Converter<haylen::graphics3d::Material3D::BlendEquation> {
    static constexpr std::array<std::string_view, 6> kFields{"colorOperation", "sourceColor", "destinationColor", "alphaOperation", "sourceAlpha", "destinationAlpha"};

    static void push(lua_State* L, const haylen::graphics3d::Material3D::BlendEquation& equation) {
        lua_createtable(L, 0, static_cast<int>(kFields.size()));
        Stack::push(L, equation.colorOperation);
        lua_setfield(L, -2, "colorOperation");
        Stack::push(L, equation.sourceColor);
        lua_setfield(L, -2, "sourceColor");
        Stack::push(L, equation.destinationColor);
        lua_setfield(L, -2, "destinationColor");
        Stack::push(L, equation.alphaOperation);
        lua_setfield(L, -2, "alphaOperation");
        Stack::push(L, equation.sourceAlpha);
        lua_setfield(L, -2, "sourceAlpha");
        Stack::push(L, equation.destinationAlpha);
        lua_setfield(L, -2, "destinationAlpha");
    }

    static haylen::graphics3d::Material3D::BlendEquation read(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const Options fields(L, index, {kFields});
        haylen::graphics3d::Material3D::BlendEquation equation;
        fields.read("colorOperation", equation.colorOperation);
        fields.read("sourceColor", equation.sourceColor);
        fields.read("destinationColor", equation.destinationColor);
        fields.read("alphaOperation", equation.alphaOperation);
        fields.read("sourceAlpha", equation.sourceAlpha);
        fields.read("destinationAlpha", equation.destinationAlpha);
        return equation;
    }
};

} // namespace haylen::lua
