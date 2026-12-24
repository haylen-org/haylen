#include "3d/navigation/TeleportArc3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <optional>
#include <span>

#include "3d/navigation/NavMesh3DBinding.hpp"
#include "3d/navigation/NavQueryFilter3DBinding.hpp"
#include "haylen/lua/3d/RayWorlds3D.hpp"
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

// Traces the arc with `trace(aim, world[, options])`, where the world is of any class of `RayWorlds3D`, such as a `PhysicsWorld3D` or a `RenderWorld3D`, and returns whether it found a landing. The options name a `navMesh` with its `filter` and the filter of the world.
int TeleportArc3DBinding::trace(lua_State* L) {
    TeleportArc3D& arc = lua::Userdata::check<TeleportArc3D>(L, 1);
    const auto aim = lua::Stack::read<haylen::math::Ray3D>(L, 2);
    const lua::RayWorlds3D::World& world = lua::RayWorlds3D::check(L, 3);
    const NavMesh3D* mesh = nullptr;
    const haylen::navigation3d::NavQueryFilter3D* areas = nullptr;
    const bool hasOptions = !lua_isnoneornil(L, 4);
    if (hasOptions) {
        luaL_checktype(L, 4, LUA_TTABLE);
        const lua::Options fields(L, 4, {kTraceFields, world.filterFields});
        if (lua_getfield(L, 4, "navMesh") != LUA_TNIL) {
            mesh = &lua::Userdata::check<NavMesh3D>(L, -1);
        }
        lua_pop(L, 1);

        if (lua_getfield(L, 4, "filter") != LUA_TNIL) {
            areas = &lua::Userdata::check<ScriptedNavQueryFilter3D>(L, -1).filter;
        }
        lua_pop(L, 1);
    }

    bool landed = false;
    // clang-format off
    world.cast(L, 3, hasOptions ? 4 : 0, [&](lua::RayWorlds3D::Cast cast) {
        landed = arc.trace(aim, cast, mesh, areas);
    });
    // clang-format on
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
