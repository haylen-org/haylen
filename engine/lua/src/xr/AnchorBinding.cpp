#include "xr/AnchorBinding.hpp"

#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::xr {

int AnchorBinding::id(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Anchor>(L, 1).getId());
    return 1;
}

int AnchorBinding::tracked(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Anchor>(L, 1).getLocation().tracked);
    return 1;
}

int AnchorBinding::position(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Anchor>(L, 1).getLocation().pose.position);
    return 1;
}

int AnchorBinding::orientation(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Anchor>(L, 1).getLocation().pose.orientation);
    return 1;
}

int AnchorBinding::persistentId(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Anchor>(L, 1).getPersistentId());
    return 1;
}

int AnchorBinding::label(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Anchor>(L, 1).getLabel());
    return 1;
}

int AnchorBinding::addedByApp(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Anchor>(L, 1).isAddedByApp());
    return 1;
}

int AnchorBinding::removed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Anchor>(L, 1).isRemoved());
    return 1;
}

int AnchorBinding::remove(lua_State* L) {
    lua::Userdata::check<haylen::xr::Anchor>(L, 1).remove();
    return 0;
}

void AnchorBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::xr::Anchor>(L).property("id", &id).property("tracked", &tracked).property("position", &position).property("orientation", &orientation).property("persistentId", &persistentId).property("label", &label).property("addedByApp", &addedByApp).property("removed", &removed).function("remove", &lua::Binding::native<&remove>).meta("__eq", &lua::Userdata::equal<haylen::xr::Anchor>).install();
}

} // namespace haylen::lua::xr
