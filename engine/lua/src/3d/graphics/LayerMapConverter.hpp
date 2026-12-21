#pragma once

#include <lua.hpp>

#include <array>
#include <stdexcept>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua {

// A map of the layers of a material crosses into Lua as `{layer, texCoord, offset, rotation, scale, wrapU, wrapV}`, whose layer counts the layers of the layer texture from 1, and `nil` stands for no map.
template <> struct Converter<haylen::graphics3d::Material3D::LayerMap> {
    static constexpr std::array<std::string_view, 7> kFields{"layer", "texCoord", "offset", "rotation", "scale", "wrapU", "wrapV"};

    static void push(lua_State* L, const haylen::graphics3d::Material3D::LayerMap& map) {
        if (map.layer < 0) {
            lua_pushnil(L);
            return;
        }

        lua_createtable(L, 0, static_cast<int>(kFields.size()));
        Stack::push(L, map.layer + 1);
        lua_setfield(L, -2, "layer");
        Stack::push(L, map.texCoord);
        lua_setfield(L, -2, "texCoord");
        Stack::push(L, map.offset);
        lua_setfield(L, -2, "offset");
        Stack::push(L, map.rotation);
        lua_setfield(L, -2, "rotation");
        Stack::push(L, map.scale);
        lua_setfield(L, -2, "scale");
        Stack::push(L, map.wrapU);
        lua_setfield(L, -2, "wrapU");
        Stack::push(L, map.wrapV);
        lua_setfield(L, -2, "wrapV");
    }

    static haylen::graphics3d::Material3D::LayerMap read(lua_State* L, int index) {
        haylen::graphics3d::Material3D::LayerMap map;
        if (lua_isnil(L, index)) {
            return map;
        }

        luaL_checktype(L, index, LUA_TTABLE);
        const Options fields(L, index, {kFields});
        int layer = 0;
        fields.read("layer", layer);
        if (layer < 1) {
            throw std::invalid_argument("A map of the layers of a material names its \"layer\", a layer of its layer texture counted from 1, or is nil for no map.");
        }

        map.layer = layer - 1;
        fields.read("texCoord", map.texCoord);
        fields.read("offset", map.offset);
        fields.read("rotation", map.rotation);
        fields.read("scale", map.scale);
        fields.read("wrapU", map.wrapU);
        fields.read("wrapV", map.wrapV);
        return map;
    }
};

} // namespace haylen::lua
