#include "3d/navigation/TeleportArc3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/navigation/NavMesh3DBinding.hpp"
#include "3d/navigation/NavQueryFilter3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/PhysicsWorldQuery3DBinding.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::navigation3d {

using haylen::navigation3d::NavMesh3D;
using haylen::navigation3d::TeleportArc3D;

int TeleportArc3DBinding::create(lua_State* L) {
    TeleportArc3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kFields});
        fields.read("speed", options.speed);
        fields.read("gravity", options.gravity);
        fields.read("maxSeconds", options.maxSeconds);
        fields.read("segments", options.segments);
        fields.read("maxSlope", options.maxSlope);
        fields.read("meshDistance", options.meshDistance);
    }

    lua::Userdata::emplace<TeleportArc3D>(L, options);
    return 1;
}

template <float TeleportArc3D::Options::* Field> int TeleportArc3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TeleportArc3D>(L, 1).getOptions().*Field);
    return 1;
}

template <float TeleportArc3D::Options::* Field> int TeleportArc3DBinding::setOption(lua_State* L) {
    TeleportArc3D& arc = lua::Userdata::check<TeleportArc3D>(L, 1);
    TeleportArc3D::Options options = arc.getOptions();
    options.*Field = lua::Stack::read<float>(L, 3);
    arc.setOptions(options);
    return 0;
}

int TeleportArc3DBinding::segments(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TeleportArc3D>(L, 1).getOptions().segments);
    return 1;
}

int TeleportArc3DBinding::setSegments(lua_State* L) {
    TeleportArc3D& arc = lua::Userdata::check<TeleportArc3D>(L, 1);
    TeleportArc3D::Options options = arc.getOptions();
    options.segments = lua::Stack::read<int>(L, 3);
    arc.setOptions(options);
    return 0;
}

// Traces the arc with `trace(aim, world[, options])`, where the world is a `PhysicsWorld3D` or a `RenderWorld3D`, and returns whether it found a landing. The options name a `navMesh` with its `filter` and the filter of the world: `mask`, `sensors` and `ignore` of physics, or `layers` and `hidden` of a render world.
int TeleportArc3DBinding::trace(lua_State* L) {
    TeleportArc3D& arc = lua::Userdata::check<TeleportArc3D>(L, 1);
    const auto aim = lua::Stack::read<haylen::math::Ray3D>(L, 2);
    haylen::physics3d::PhysicsWorld3D* physics = lua::Userdata::test<haylen::physics3d::PhysicsWorld3D>(L, 3);
    const haylen::graphics3d::RenderWorld3D* render = lua::Userdata::test<haylen::graphics3d::RenderWorld3D>(L, 3);
    if (physics == nullptr && render == nullptr) {
        return luaL_typeerror(L, 3, "PhysicsWorld3D or RenderWorld3D");
    }

    if (physics != nullptr && physics->isDestroyed()) {
        throw std::runtime_error("The 3D physics world was destroyed.");
    }

    const bool hasOptions = !lua_isnoneornil(L, 4);
    if (hasOptions) {
        luaL_checktype(L, 4, LUA_TTABLE);
    }

    const std::span<const std::string_view> worldFields = physics != nullptr ? std::span<const std::string_view>(physics3d::PhysicsWorldQuery3DBinding::kFilterFields) : std::span<const std::string_view>(kRenderFields);
    const NavMesh3D* mesh = nullptr;
    const haylen::navigation3d::NavQueryFilter3D* areas = nullptr;
    physics3d::PhysicsWorldQuery3DBinding::Filter filter;
    haylen::graphics3d::RenderWorld3D::RaycastOptions raycast;
    if (hasOptions) {
        const lua::Options fields(L, 4, {kTraceFields, worldFields});
        if (lua_getfield(L, 4, "navMesh") != LUA_TNIL) {
            mesh = &lua::Userdata::check<NavMesh3D>(L, -1);
        }
        lua_pop(L, 1);

        if (lua_getfield(L, 4, "filter") != LUA_TNIL) {
            areas = &lua::Userdata::check<ScriptedNavQueryFilter3D>(L, -1).filter;
        }
        lua_pop(L, 1);

        if (physics != nullptr) {
            physics3d::PhysicsWorldQuery3DBinding::readFilterFields(L, 4, fields, filter);
        } else {
            fields.read("layers", raycast.layers);
            fields.read("hidden", raycast.hidden);
        }
    }

    // clang-format off
    const auto castPhysics = [physics, &filter](const haylen::math::Ray3D& segment) -> std::optional<haylen::math::RayHit3D> {
        const std::optional<haylen::physics3d::RaycastHit3D> met = physics->raycast(segment, filter.get());
        if (!met) {
            return std::nullopt;
        }

        return met->hit;
    };
    const auto castRender = [render, &raycast](const haylen::math::Ray3D& segment) -> std::optional<haylen::math::RayHit3D> {
        const std::optional<haylen::graphics3d::RenderWorld3D::Hit> met = render->raycast(segment, raycast);
        if (!met) {
            return std::nullopt;
        }

        return haylen::math::RayHit3D{.point = met->point, .normal = met->normal, .distance = met->distance, .fraction = segment.fractionAt(met->distance)};
    };
    // clang-format on

    const bool landed = physics != nullptr ? arc.trace(aim, castPhysics, mesh, areas) : arc.trace(aim, castRender, mesh, areas);
    lua::Stack::push(L, landed);
    return 1;
}

int TeleportArc3DBinding::points(lua_State* L) {
    const std::span<const haylen::math::Vec3> values = lua::Userdata::check<TeleportArc3D>(L, 1).getPoints();
    lua_createtable(L, static_cast<int>(values.size()), 0);
    for (std::size_t index = 0; index < values.size(); ++index) {
        lua::Stack::push(L, values[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int TeleportArc3DBinding::hit(lua_State* L) {
    const std::optional<haylen::math::RayHit3D>& met = lua::Userdata::check<TeleportArc3D>(L, 1).getHit();
    if (!met) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 4);
    lua::Stack::push(L, met->point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, met->normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, met->distance);
    lua_setfield(L, -2, "distance");
    lua::Stack::push(L, met->fraction);
    lua_setfield(L, -2, "fraction");
    return 1;
}

int TeleportArc3DBinding::landing(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TeleportArc3D>(L, 1).getLanding());
    return 1;
}

void TeleportArc3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<TeleportArc3D>(L)
        .property("speed", &lua::Binding::native<&getOption<&TeleportArc3D::Options::speed>>, &lua::Binding::native<&setOption<&TeleportArc3D::Options::speed>>)
        .property("gravity", &lua::Binding::native<&getOption<&TeleportArc3D::Options::gravity>>, &lua::Binding::native<&setOption<&TeleportArc3D::Options::gravity>>)
        .property("maxSeconds", &lua::Binding::native<&getOption<&TeleportArc3D::Options::maxSeconds>>, &lua::Binding::native<&setOption<&TeleportArc3D::Options::maxSeconds>>)
        .property("segments", &lua::Binding::native<&segments>, &lua::Binding::native<&setSegments>)
        .property("maxSlope", &lua::Binding::native<&getOption<&TeleportArc3D::Options::maxSlope>>, &lua::Binding::native<&setOption<&TeleportArc3D::Options::maxSlope>>)
        .property("meshDistance", &lua::Binding::native<&getOption<&TeleportArc3D::Options::meshDistance>>, &lua::Binding::native<&setOption<&TeleportArc3D::Options::meshDistance>>)
        .property("points", &lua::Binding::native<&points>)
        .property("hit", &lua::Binding::native<&hit>)
        .property("landing", &lua::Binding::native<&landing>)
        .function("trace", &lua::Binding::native<&trace>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::navigation3d
