#pragma once

#include <lua.hpp>

#include "3d/graphics/Material3DBinding.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

// The cap of a material crosses into Lua as `false` for a cut that stays open, `true` for the material itself, or the `Material3D` that closes its cuts.
template <> struct Converter<haylen::graphics3d::Material3D::ClipCap> {
    using ClipCap = haylen::graphics3d::Material3D::ClipCap;

    static void push(lua_State* L, const ClipCap& cap) {
        if (cap.closes && cap.material) {
            graphics3d::Material3DBinding::push(L, *cap.material);
            return;
        }

        lua_pushboolean(L, cap.closes ? 1 : 0);
    }

    static ClipCap read(lua_State* L, int index) {
        if (lua_isboolean(L, index)) {
            return {.closes = lua_toboolean(L, index) != 0};
        }

        return ClipCap::of(Userdata::check<haylen::graphics3d::Material3D>(L, index));
    }
};

} // namespace haylen::lua
