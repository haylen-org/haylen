#include "graphics/GizmoContextBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>

#include "haylen/graphics/GizmoDrag.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::graphics {

using haylen::graphics::GizmoDrag;
using haylen::math::Ray3D;
using haylen::math::Vec2;
using haylen::math::Vec3;
using CallContext = ScriptedGizmoHandle::CallContext;

std::shared_ptr<CallContext> GizmoContextBinding::create(lua_State* L) {
    return lua::Userdata::emplace<CallContext>(L, std::make_shared<CallContext>());
}

const CallContext& GizmoContextBinding::check(lua_State* L) {
    const CallContext& context = lua::Userdata::check<CallContext>(L, 1);
    if (!context.active) {
        throw std::logic_error("A gizmo context works only while the call of its handler runs. Read what the handler needs during that call.");
    }

    return context;
}

const haylen::graphics::GizmoView& GizmoContextBinding::checkView(lua_State* L) {
    const CallContext& context = check(L);
    if (!context.view) {
        throw std::logic_error("The gizmo handed this call of the handler no view.");
    }

    return *context.view;
}

int GizmoContextBinding::mode(lua_State* L) {
    lua::Stack::push(L, check(L).values.mode);
    return 1;
}

int GizmoContextBinding::origin(lua_State* L) {
    lua::Stack::push(L, check(L).values.origin);
    return 1;
}

int GizmoContextBinding::axes(lua_State* L) {
    lua::Stack::push(L, check(L).values.axes);
    return 1;
}

int GizmoContextBinding::rotation(lua_State* L) {
    lua::Stack::push(L, check(L).values.rotation);
    return 1;
}

int GizmoContextBinding::size(lua_State* L) {
    lua::Stack::push(L, check(L).values.size);
    return 1;
}

int GizmoContextBinding::unit(lua_State* L) {
    lua::Stack::push(L, check(L).values.unit);
    return 1;
}

int GizmoContextBinding::moveStep(lua_State* L) {
    lua::Stack::push(L, check(L).values.moveStep);
    return 1;
}

int GizmoContextBinding::rotateStep(lua_State* L) {
    lua::Stack::push(L, check(L).values.rotateStep);
    return 1;
}

int GizmoContextBinding::scaleStep(lua_State* L) {
    lua::Stack::push(L, check(L).values.scaleStep);
    return 1;
}

int GizmoContextBinding::project(lua_State* L) {
    lua::Stack::push(L, checkView(L).project(lua::Stack::read<Vec3>(L, 2)));
    return 1;
}

int GizmoContextBinding::ray(lua_State* L) {
    const Vec2 point{static_cast<float>(luaL_checknumber(L, 2)), static_cast<float>(luaL_checknumber(L, 3))};
    lua::Stack::push(L, checkView(L).getRay(point));
    return 1;
}

int GizmoContextBinding::direction(lua_State* L) {
    lua::Stack::push(L, checkView(L).getDirection(lua::Stack::read<Vec3>(L, 2)));
    return 1;
}

int GizmoContextBinding::unitLength(lua_State* L) {
    lua::Stack::push(L, checkView(L).getUnitLength(lua::Stack::read<Vec3>(L, 2)));
    return 1;
}

int GizmoContextBinding::pointDistance(lua_State* L) {
    const haylen::graphics::GizmoView& view = checkView(L);
    lua::Stack::push(L, GizmoDrag::getPointDistance(view, lua::Stack::read<Ray3D>(L, 2), lua::Stack::read<Vec3>(L, 3)));
    return 1;
}

int GizmoContextBinding::segmentDistance(lua_State* L) {
    const haylen::graphics::GizmoView& view = checkView(L);
    lua::Stack::push(L, GizmoDrag::getSegmentDistance(view, lua::Stack::read<Ray3D>(L, 2), lua::Stack::read<Vec3>(L, 3), lua::Stack::read<Vec3>(L, 4)));
    return 1;
}

int GizmoContextBinding::ringDistance(lua_State* L) {
    const haylen::graphics::GizmoView& view = checkView(L);
    const auto radius = static_cast<float>(luaL_checknumber(L, 5));
    lua::Stack::push(L, GizmoDrag::getRingDistance(view, lua::Stack::read<Ray3D>(L, 2), lua::Stack::read<Vec3>(L, 3), lua::Stack::read<Vec3>(L, 4), radius));
    return 1;
}

int GizmoContextBinding::ringGrabPoint(lua_State* L) {
    const haylen::graphics::GizmoView& view = checkView(L);
    const auto radius = static_cast<float>(luaL_checknumber(L, 4));
    lua::Stack::push(L, GizmoDrag::getRingGrabPoint(view, lua::Stack::read<Vec3>(L, 2), lua::Stack::read<Vec3>(L, 3), radius));
    return 1;
}

int GizmoContextBinding::axisTravel(lua_State* L) {
    static_cast<void>(check(L));
    lua::Stack::push(L, GizmoDrag::getAxisTravel(lua::Stack::read<Vec3>(L, 2), lua::Stack::read<Vec3>(L, 3), lua::Stack::read<Ray3D>(L, 4), lua::Stack::read<Ray3D>(L, 5)));
    return 1;
}

int GizmoContextBinding::planeTravel(lua_State* L) {
    static_cast<void>(check(L));
    lua::Stack::push(L, GizmoDrag::getPlaneTravel(lua::Stack::read<Vec3>(L, 2), lua::Stack::read<Vec3>(L, 3), lua::Stack::read<Ray3D>(L, 4), lua::Stack::read<Ray3D>(L, 5)));
    return 1;
}

int GizmoContextBinding::cast(lua_State* L) {
    static_cast<void>(check(L));
    lua::Stack::push(L, GizmoDrag::cast(lua::Stack::read<Ray3D>(L, 2), lua::Stack::read<Vec3>(L, 3), lua::Stack::read<Vec3>(L, 4)));
    return 1;
}

int GizmoContextBinding::axisOpacity(lua_State* L) {
    const haylen::graphics::GizmoView& view = checkView(L);
    const auto length = static_cast<float>(luaL_checknumber(L, 4));
    lua::Stack::push(L, GizmoDrag::getAxisOpacity(view, lua::Stack::read<Vec3>(L, 2), lua::Stack::read<Vec3>(L, 3), length));
    return 1;
}

int GizmoContextBinding::planeOpacity(lua_State* L) {
    const haylen::graphics::GizmoView& view = checkView(L);
    const auto length = static_cast<float>(luaL_checknumber(L, 5));
    lua::Stack::push(L, GizmoDrag::getPlaneOpacity(view, lua::Stack::read<Vec3>(L, 2), lua::Stack::read<Vec3>(L, 3), lua::Stack::read<Vec3>(L, 4), length));
    return 1;
}

int GizmoContextBinding::snap(lua_State* L) {
    static_cast<void>(check(L));
    lua::Stack::push(L, GizmoDrag::snap(static_cast<float>(luaL_checknumber(L, 2)), static_cast<float>(luaL_checknumber(L, 3))));
    return 1;
}

void GizmoContextBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<CallContext>(L)
        .property("mode", &lua::Binding::native<&mode>)
        .property("origin", &lua::Binding::native<&origin>)
        .property("axes", &lua::Binding::native<&axes>)
        .property("rotation", &lua::Binding::native<&rotation>)
        .property("size", &lua::Binding::native<&size>)
        .property("unit", &lua::Binding::native<&unit>)
        .property("moveStep", &lua::Binding::native<&moveStep>)
        .property("rotateStep", &lua::Binding::native<&rotateStep>)
        .property("scaleStep", &lua::Binding::native<&scaleStep>)
        .function("project", &lua::Binding::native<&project>)
        .function("ray", &lua::Binding::native<&ray>)
        .function("direction", &lua::Binding::native<&direction>)
        .function("unitLength", &lua::Binding::native<&unitLength>)
        .function("pointDistance", &lua::Binding::native<&pointDistance>)
        .function("segmentDistance", &lua::Binding::native<&segmentDistance>)
        .function("ringDistance", &lua::Binding::native<&ringDistance>)
        .function("ringGrabPoint", &lua::Binding::native<&ringGrabPoint>)
        .function("axisTravel", &lua::Binding::native<&axisTravel>)
        .function("planeTravel", &lua::Binding::native<&planeTravel>)
        .function("cast", &lua::Binding::native<&cast>)
        .function("axisOpacity", &lua::Binding::native<&axisOpacity>)
        .function("planeOpacity", &lua::Binding::native<&planeOpacity>)
        .function("snap", &lua::Binding::native<&snap>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics
