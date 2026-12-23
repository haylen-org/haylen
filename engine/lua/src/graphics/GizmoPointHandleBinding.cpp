#include "graphics/GizmoPointHandleBinding.hpp"

#include <lua.hpp>

#include <optional>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics {

using haylen::graphics::GizmoPointHandle;

int GizmoPointHandleBinding::getName(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<GizmoPointHandle>(L, 1).getName());
    return 1;
}

int GizmoPointHandleBinding::getPoint(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<GizmoPointHandle>(L, 1).getPoint());
    return 1;
}

int GizmoPointHandleBinding::setPoint(lua_State* L) {
    lua::Userdata::check<GizmoPointHandle>(L, 1).setPoint(lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

int GizmoPointHandleBinding::getAnchor(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<GizmoPointHandle>(L, 1).getAnchor());
    return 1;
}

int GizmoPointHandleBinding::setAnchor(lua_State* L) {
    lua::Userdata::check<GizmoPointHandle>(L, 1).setAnchor(lua::Stack::read<std::optional<haylen::math::Vec3>>(L, 3));
    return 0;
}

void GizmoPointHandleBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<GizmoPointHandle>(L)
        .property("name", &lua::Binding::native<&getName>)
        .property("point", &lua::Binding::native<&getPoint>, &lua::Binding::native<&setPoint>)
        .property("anchor", &lua::Binding::native<&getAnchor>, &lua::Binding::native<&setAnchor>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<GizmoPointHandle>>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics
