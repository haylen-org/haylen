#include "3d/graphics/ViewGizmo3DBinding.hpp"

#include <lua.hpp>

#include <optional>

#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Camera3D;
using haylen::graphics3d::ViewGizmo3D;

int ViewGizmo3DBinding::create(lua_State* L) {
    ViewGizmo3D::Options options{};
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "corner", options.corner);
        lua::Table::readField(L, 1, "size", options.size);
        lua::Table::readField(L, 1, "margin", options.margin);
        lua::Table::readField(L, 1, "touchReach", options.touchReach);
    }

    lua::Userdata::emplace<ViewGizmo3D>(L, std::make_shared<ViewGizmo3D>(lua::Runtime::getEngine(L).getGraphics(), options));
    return 1;
}

// Draws the gizmo over the corner of the view of a camera with `render(camera[, destination])`, after the app rendered the view of the camera.
int ViewGizmo3DBinding::render(lua_State* L) {
    ViewGizmo3D& gizmo = lua::Userdata::check<ViewGizmo3D>(L, 1);
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    gizmo.render(lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getRenderer(), camera, Camera3DBinding::readDestination(L, 3));
    return 0;
}

// Lists the balls with `axes(camera[, destination])`, from the farthest to the nearest, each a table of its `direction`, its point `x` and `y`, its `depth`, `radius`, `color` and `label`, and whether it is `positive`.
int ViewGizmo3DBinding::axes(lua_State* L) {
    ViewGizmo3D& gizmo = lua::Userdata::check<ViewGizmo3D>(L, 1);
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    const std::span<const ViewGizmo3D::Axis> shown = gizmo.getAxes(camera, Camera3DBinding::readDestination(L, 3));
    lua_createtable(L, static_cast<int>(shown.size()), 0);
    lua_Integer item = 0;
    for (const ViewGizmo3D::Axis& axis : shown) {
        lua_createtable(L, 0, 8);
        lua::Stack::push(L, axis.direction);
        lua_setfield(L, -2, "direction");
        lua::Stack::push(L, axis.point.x);
        lua_setfield(L, -2, "x");
        lua::Stack::push(L, axis.point.y);
        lua_setfield(L, -2, "y");
        lua::Stack::push(L, axis.depth);
        lua_setfield(L, -2, "depth");
        lua::Stack::push(L, axis.radius);
        lua_setfield(L, -2, "radius");
        lua::Stack::push(L, axis.color);
        lua_setfield(L, -2, "color");
        lua::Stack::push(L, axis.label);
        lua_setfield(L, -2, "label");
        lua::Stack::push(L, axis.positive);
        lua_setfield(L, -2, "positive");
        lua_rawseti(L, -2, ++item);
    }

    return 1;
}

// Names the axis under a point with `pick(camera, x, y[, options])`, as its direction, or `nil`, with the options `touch` and `destination`.
int ViewGizmo3DBinding::pick(lua_State* L) {
    ViewGizmo3D& gizmo = lua::Userdata::check<ViewGizmo3D>(L, 1);
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    const haylen::math::Vec2 point{static_cast<float>(luaL_checknumber(L, 3)), static_cast<float>(luaL_checknumber(L, 4))};
    bool touch = false;
    std::optional<haylen::math::Rect2D> destination;
    if (!lua_isnoneornil(L, 5)) {
        luaL_checktype(L, 5, LUA_TTABLE);
        lua::Table::checkFields(L, 5, {kPickFields});
        lua::Table::readField(L, 5, "touch", touch);
        lua::Table::readField(L, 5, "destination", destination);
    }

    const haylen::math::Rect2D area = destination ? *destination : lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getVisibleRect();
    lua::Stack::push(L, gizmo.pick(camera, area, point, touch));
    return 1;
}

void ViewGizmo3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<ViewGizmo3D>(L)
        .property("corner", &lua::Binding::native<&ViewEffect3DBinding::getOption<ViewGizmo3D, &ViewGizmo3D::Options::corner>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ViewGizmo3D, &ViewGizmo3D::Options::corner>>)
        .property("size", &lua::Binding::native<&ViewEffect3DBinding::getOption<ViewGizmo3D, &ViewGizmo3D::Options::size>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ViewGizmo3D, &ViewGizmo3D::Options::size>>)
        .property("margin", &lua::Binding::native<&ViewEffect3DBinding::getOption<ViewGizmo3D, &ViewGizmo3D::Options::margin>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ViewGizmo3D, &ViewGizmo3D::Options::margin>>)
        .property("touchReach", &lua::Binding::native<&ViewEffect3DBinding::getOption<ViewGizmo3D, &ViewGizmo3D::Options::touchReach>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ViewGizmo3D, &ViewGizmo3D::Options::touchReach>>)
        .function("render", &lua::Binding::native<&render>)
        .function("axes", &lua::Binding::native<&axes>)
        .function("pick", &lua::Binding::native<&pick>)
        .meta("__eq", &lua::Userdata::equal<ViewGizmo3D>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
