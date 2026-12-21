#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua {

// A texture transform of a material crosses into Lua as `{texCoord, offset, rotation, scale}`, and the maps of a material hold the same fields beside their own.
template <> struct Converter<haylen::graphics3d::Material3D::TextureTransform> {
    static constexpr std::array<std::string_view, 4> kFields{"texCoord", "offset", "rotation", "scale"};

    static void push(lua_State* L, const haylen::graphics3d::Material3D::TextureTransform& transform) {
        lua_createtable(L, 0, static_cast<int>(kFields.size()));
        setFields(L, transform);
    }

    static haylen::graphics3d::Material3D::TextureTransform read(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const Options fields(L, index, {kFields});
        haylen::graphics3d::Material3D::TextureTransform transform;
        readFields(fields, transform);
        return transform;
    }

    // Sets the fields of the transform on the table at the top of the stack.
    static void setFields(lua_State* L, const haylen::graphics3d::Material3D::TextureTransform& transform) {
        Stack::push(L, transform.texCoord);
        lua_setfield(L, -2, "texCoord");
        Stack::push(L, transform.offset);
        lua_setfield(L, -2, "offset");
        Stack::push(L, transform.rotation);
        lua_setfield(L, -2, "rotation");
        Stack::push(L, transform.scale);
        lua_setfield(L, -2, "scale");
    }

    static void readFields(const Options& fields, haylen::graphics3d::Material3D::TextureTransform& transform) {
        fields.read("texCoord", transform.texCoord);
        fields.read("offset", transform.offset);
        fields.read("rotation", transform.rotation);
        fields.read("scale", transform.scale);
    }
};

} // namespace haylen::lua
