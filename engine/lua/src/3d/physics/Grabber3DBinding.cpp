#include "3d/physics/Grabber3DBinding.hpp"

#include <memory>
#include <optional>
#include <stdexcept>

#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Ray3D.hpp"
#include "runtime/KeptObjects.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::Grabber3D;

Grabber3D& Grabber3DBinding::check(lua_State* L) {
    ScriptedGrabber& scripted = lua::Userdata::check<ScriptedGrabber>(L, 1);
    if (scripted.world->isDestroyed()) {
        throw std::runtime_error("The 3D physics world of the grabber was destroyed.");
    }

    return scripted.helper;
}

// Makes a grabber with `world:addGrabber([{strength, spring, mask}])`. Its user value is the world object.
int Grabber3DBinding::addGrabber(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D>& world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, 1);
    Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kGrabberFields});
        fields.read("strength", options.strength);
        if (fields.push("spring")) {
            options.spring = readSpring(L, -1, options.spring);
            lua_pop(L, 1);
        }

        if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
            options.mask = Body3DBinding::readCategories(L, -1, "a 3D grabber", "mask");
        }

        lua_pop(L, 1);
    }

    lua::Userdata::emplace<ScriptedGrabber>(L, world, options);
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    lua::KeptObjects::keep(L, 1, -1);
    return 1;
}

// Takes a body with `grab(ray)`, which returns whether the first body the ray hits was dynamic and taken, or with `grab(body, point)`.
int Grabber3DBinding::grab(lua_State* L) {
    Grabber3D& grabber = check(L);
    if (lua::Userdata::test<ScriptedBody3D>(L, 2) != nullptr) {
        grabber.grab(Body3DBinding::check(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3));
        lua::Stack::push(L, true);
        return 1;
    }

    lua::Stack::push(L, grabber.grab(lua::Userdata::check<haylen::math::Ray3D>(L, 2)));
    return 1;
}

int Grabber3DBinding::moveTo(lua_State* L) {
    check(L).moveTo(lua::Stack::read<haylen::math::Vec3>(L, 2));
    return 0;
}

int Grabber3DBinding::release(lua_State* L) {
    check(L).release();
    return 0;
}

int Grabber3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedGrabber>(L, 1).helper.destroy();
    lua_getiuservalue(L, 1, 1);
    lua::KeptObjects::release(L, -1, 1);
    return 0;
}

int Grabber3DBinding::isValid(lua_State* L) {
    const ScriptedGrabber& scripted = lua::Userdata::check<ScriptedGrabber>(L, 1);
    lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
    return 1;
}

int Grabber3DBinding::isHolding(lua_State* L) {
    lua::Stack::push(L, check(L).isHolding());
    return 1;
}

// Returns the body that the grabber holds, or `nil`.
int Grabber3DBinding::getBody(lua_State* L) {
    const std::optional<haylen::physics3d::Body3D>& held = check(L).getBody();
    if (!held) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    Physics3DBinding::pushBody(L, -1, *held);
    return 1;
}

int Grabber3DBinding::getHandle(lua_State* L) {
    lua::Stack::push(L, check(L).getHandle());
    return 1;
}

int Grabber3DBinding::getTarget(lua_State* L) {
    lua::Stack::push(L, check(L).getTarget());
    return 1;
}

Grabber3D::Spring Grabber3DBinding::readSpring(lua_State* L, int index, Grabber3D::Spring spring) {
    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    const lua::Options fields(L, table, {kSpringFields});
    fields.read("frequency", spring.frequency);
    fields.read("damping", spring.damping);
    return spring;
}

int Grabber3DBinding::getSpring(lua_State* L) {
    const Grabber3D::Spring& spring = check(L).getOptions().spring;
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, spring.frequency);
    lua_setfield(L, -2, "frequency");
    lua::Stack::push(L, spring.damping);
    lua_setfield(L, -2, "damping");
    return 1;
}

int Grabber3DBinding::setSpring(lua_State* L) {
    Grabber3D& grabber = check(L);
    Options options = grabber.getOptions();
    options.spring = readSpring(L, 3, options.spring);
    grabber.setOptions(options);
    return 0;
}

template <auto Field> int Grabber3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().*Field);
    return 1;
}

template <auto Field> int Grabber3DBinding::setOption(lua_State* L) {
    Grabber3D& grabber = check(L);
    Options options = grabber.getOptions();
    options.*Field = lua::Stack::read<float>(L, 3);
    grabber.setOptions(options);
    return 0;
}

int Grabber3DBinding::getMask(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getOptions().mask));
    return 1;
}

int Grabber3DBinding::setMask(lua_State* L) {
    Grabber3D& grabber = check(L);
    Options options = grabber.getOptions();
    options.mask = Body3DBinding::readCategories(L, 3, "a 3D grabber", "mask");
    grabber.setOptions(options);
    return 0;
}

void Grabber3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedGrabber>(L).function("grab", &lua::Binding::native<&grab>).function("moveTo", &lua::Binding::native<&moveTo>).function("release", &lua::Binding::native<&release>).function("destroy", &lua::Binding::native<&destroy>).property("valid", &lua::Binding::native<&isValid>).property("holding", &lua::Binding::native<&isHolding>).property("body", &lua::Binding::native<&getBody>).property("handle", &lua::Binding::native<&getHandle>).property("target", &lua::Binding::native<&getTarget>).property("strength", &lua::Binding::native<&getOption<&Options::strength>>, &lua::Binding::native<&setOption<&Options::strength>>).property("spring", &lua::Binding::native<&getSpring>, &lua::Binding::native<&setSpring>).property("mask", &lua::Binding::native<&getMask>, &lua::Binding::native<&setMask>).install();
}

} // namespace haylen::lua::physics3d
