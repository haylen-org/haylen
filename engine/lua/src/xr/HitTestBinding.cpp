#include "xr/HitTestBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "xr/SessionBinding.hpp"

namespace haylen::lua::xr {

int HitTestBinding::space(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::Space>::name(lua::Userdata::check<haylen::xr::HitTest>(L, 1).getOptions().space));
    return 1;
}

int HitTestBinding::origin(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::HitTest>(L, 1).getOptions().origin);
    return 1;
}

int HitTestBinding::direction(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::HitTest>(L, 1).getOptions().direction);
    return 1;
}

int HitTestBinding::kinds(lua_State* L) {
    const std::uint32_t bits = lua::Userdata::check<haylen::xr::HitTest>(L, 1).getOptions().kinds;
    lua_createtable(L, 4, 0);
    lua_Integer slot = 1;
    for (const auto& entry : haylen::core::EnumNames<haylen::xr::HitTest::Kind>::kNames) {
        if ((bits & (1U << static_cast<std::uint32_t>(entry.second))) != 0) {
            lua::Stack::push(L, entry.first);
            lua_rawseti(L, -2, slot++);
        }
    }

    return 1;
}

int HitTestBinding::hits(lua_State* L) {
    const std::span<const haylen::xr::HitTest::Hit> all = lua::Userdata::check<haylen::xr::HitTest>(L, 1).getHits();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        const haylen::xr::HitTest::Hit& hit = all[index];
        lua_createtable(L, 0, 5);
        SessionBinding::pushPose(L, hit.pose);
        lua::Stack::push(L, hit.distance);
        lua_setfield(L, -2, "distance");
        lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::HitTest::Kind>::name(hit.kind));
        lua_setfield(L, -2, "kind");
        lua::Stack::push(L, hit.plane);
        lua_setfield(L, -2, "plane");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int HitTestBinding::removed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::HitTest>(L, 1).isRemoved());
    return 1;
}

int HitTestBinding::remove(lua_State* L) {
    lua::Userdata::check<haylen::xr::HitTest>(L, 1).remove();
    return 0;
}

void HitTestBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::xr::HitTest>(L).property("space", &lua::Binding::native<&space>).property("origin", &lua::Binding::native<&origin>).property("direction", &lua::Binding::native<&direction>).property("kinds", &lua::Binding::native<&kinds>).property("hits", &lua::Binding::native<&hits>).property("removed", &lua::Binding::native<&removed>).function("remove", &lua::Binding::native<&remove>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::xr::HitTest>>).install();
}

} // namespace haylen::lua::xr
