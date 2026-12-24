#include "2d/physics/Senses2DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>

#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "2d/physics/ScriptedHandle2D.hpp"
#include "ai/PerceptionBinding.hpp"
#include "ai/SensedPerceptions.hpp"
#include "haylen/2d/graphics/DebugDraw2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "runtime/KeptObjects.hpp"

namespace haylen::lua::physics2d {

using haylen::physics2d::Body2D;
using haylen::physics2d::Hearing2D;
using haylen::physics2d::Sight2D;

template <typename Sense> Sense& Senses2DBinding::check(lua_State* L) {
    Sense& scripted = lua::Userdata::check<Sense>(L, 1);
    if (!scripted.sense.isValid()) {
        throw std::runtime_error("The 2D sense was destroyed.");
    }

    return scripted;
}

std::shared_ptr<ScriptedSenses2D> Senses2DBinding::pushSenses(lua_State* L, int worldIndex) {
    const int world = lua_absindex(L, worldIndex);
    lua_getiuservalue(L, world, 1);
    if (lua_getfield(L, -1, kSenses) != LUA_TNIL) {
        lua_remove(L, -2);
        return lua::Userdata::checkShared<ScriptedSenses2D>(L, -1);
    }

    lua_pop(L, 1);
    auto senses = std::make_shared<ScriptedSenses2D>(lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, world));
    lua::Userdata::emplace<ScriptedSenses2D>(L, senses);

    lua_pushvalue(L, -1);
    lua_setfield(L, -3, kSenses);
    lua_remove(L, -2);
    return senses;
}

std::shared_ptr<haylen::ai::Perception> Senses2DBinding::pushPerception(lua_State* L, int index) {
    if (!lua_isnoneornil(L, index) && lua_getfield(L, index, "perception") != LUA_TNIL) {
        return lua::Userdata::checkShared<haylen::ai::Perception>(L, -1);
    }
    if (!lua_isnoneornil(L, index)) {
        lua_pop(L, 1);
    }

    auto perception = std::make_shared<haylen::ai::Perception>();
    lua::ai::PerceptionBinding::push(L, perception);
    return perception;
}

int Senses2DBinding::resolve(lua_State* L) {
    if (lua_isinteger(L, 1)) {
        haylen::physics2d::PhysicsWorld2D& world = lua::Userdata::check<haylen::physics2d::PhysicsWorld2D>(L, lua_upvalueindex(1));
        const Body2D body{&world, static_cast<std::uint64_t>(lua_tointeger(L, 1))};
        if (world.isDestroyed() || !body.isValid()) {
            lua_pushnil(L);
            return 1;
        }

        Physics2DBinding::push(L, lua_upvalueindex(1), body);
        return 1;
    }

    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<ScriptedHandle2D<Body2D>>(L, 1).handle.getId()));
    return 1;
}

void Senses2DBinding::attachPerception(lua_State* L, int world, int senses, int perception) {
    lua_pushvalue(L, world);
    lua_pushcclosure(L, &lua::Binding::native<&resolve>, 1);
    lua::ai::PerceptionBinding::attach(L, perception, world, -1, true);
    lua_pop(L, 1);
    lua::ai::SensedPerceptions::add(L, senses, perception);
}

void Senses2DBinding::bindSense(lua_State* L, int world, int perception, std::uint64_t body) {
    const int sense = lua_gettop(L);
    lua_createtable(L, 0, 2);
    lua_pushvalue(L, world);
    lua_setfield(L, -2, "world");
    lua_pushvalue(L, perception);
    lua_setfield(L, -2, "perception");
    lua_setiuservalue(L, sense, 1);
    lua::KeptObjects::keep(L, world, sense, body);
}

// Makes a sight on a body with `body:addSight({perception, angle, range, loseRange, eye, forward, mask, occluders, enabled})`.
int Senses2DBinding::addSight(lua_State* L) {
    lua_settop(L, 2);
    Sight2D::Options options;
    options.body = lua::Userdata::check<ScriptedHandle2D<Body2D>>(L, 1).handle;
    const std::uint64_t body = options.body.getId();
    lua_getiuservalue(L, 1, 1);
    const int world = lua_gettop(L);
    const std::shared_ptr<ScriptedSenses2D> senses = pushSenses(L, world);
    const int sensesIndex = lua_gettop(L);

    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kSightFields});
        fields.read("angle", options.angle);
        fields.read("range", options.range);
        fields.read("eye", options.eye);
        fields.read("forward", options.forward);
        fields.read("enabled", options.enabled);
        if (lua_getfield(L, 2, "loseRange") != LUA_TNIL) {
            options.loseRange = lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
            options.mask = CollisionShape2DBinding::readCategories(L, -1, "a 2D sense", "mask");
        }
        lua_pop(L, 1);
        if (lua_getfield(L, 2, "occluders") != LUA_TNIL) {
            options.occluders = CollisionShape2DBinding::readCategories(L, -1, "a 2D sense", "occluders");
        }
        lua_pop(L, 1);
    }

    options.perception = pushPerception(L, 2);
    const int perception = lua_gettop(L);
    attachPerception(L, world, sensesIndex, perception);
    lua::Userdata::emplace<Sight>(L, senses, std::move(options));
    bindSense(L, world, perception, body);
    return 1;
}

// Makes a hearing on a body with `body:addHearing({perception, range, ear, mask, occlusion, occluders, enabled})`.
int Senses2DBinding::addHearing(lua_State* L) {
    lua_settop(L, 2);
    Hearing2D::Options options;
    options.body = lua::Userdata::check<ScriptedHandle2D<Body2D>>(L, 1).handle;
    const std::uint64_t body = options.body.getId();
    lua_getiuservalue(L, 1, 1);
    const int world = lua_gettop(L);
    const std::shared_ptr<ScriptedSenses2D> senses = pushSenses(L, world);
    const int sensesIndex = lua_gettop(L);

    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kHearingFields});
        fields.read("range", options.range);
        fields.read("ear", options.ear);
        fields.read("occlusion", options.occlusion);
        fields.read("enabled", options.enabled);
        if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
            options.mask = CollisionShape2DBinding::readCategories(L, -1, "a 2D sense", "mask");
        }
        lua_pop(L, 1);
        if (lua_getfield(L, 2, "occluders") != LUA_TNIL) {
            options.occluders = CollisionShape2DBinding::readCategories(L, -1, "a 2D sense", "occluders");
        }
        lua_pop(L, 1);
    }

    options.perception = pushPerception(L, 2);
    const int perception = lua_gettop(L);
    attachPerception(L, world, sensesIndex, perception);
    lua::Userdata::emplace<Hearing>(L, senses, std::move(options));
    bindSense(L, world, perception, body);
    return 1;
}

// Reports a noise with `world:reportNoise(position, {range = 300, loudness = 1, source, team})`, which the hearings of the world hear in its next step.
int Senses2DBinding::reportNoise(lua_State* L) {
    static_cast<void>(lua::Userdata::check<haylen::physics2d::PhysicsWorld2D>(L, 1));
    haylen::physics2d::Senses2D::Noise noise;
    noise.position = lua::Stack::read<haylen::math::Vec2>(L, 2);
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kNoiseFields});
        fields.read("range", noise.range);
        fields.read("loudness", noise.loudness);
        if (lua_getfield(L, 3, "source") != LUA_TNIL) {
            noise.source = lua::Userdata::check<ScriptedHandle2D<Body2D>>(L, -1).handle;
        }
        lua_pop(L, 1);
        if (lua_getfield(L, 3, "team") != LUA_TNIL) {
            noise.team = CollisionShape2DBinding::readCategories(L, -1, "a 2D noise", "team");
        }
        lua_pop(L, 1);
    }

    const std::shared_ptr<ScriptedSenses2D> senses = pushSenses(L, 1);
    senses->senses.reportNoise(noise);
    return 0;
}

void Senses2DBinding::dispatch(lua_State* L, int worldIndex) {
    lua::Userdata::pushField(L, worldIndex, kSenses);
    if (!lua_isnil(L, -1)) {
        const std::shared_ptr<ScriptedSenses2D> senses = lua::Userdata::checkShared<ScriptedSenses2D>(L, -1);
        if (senses->senses.isValid()) {
            lua::ai::SensedPerceptions::dispatch(L, -1, senses->senses);
        }
    }

    lua_pop(L, 1);
}

void Senses2DBinding::end(lua_State* L, int worldIndex) {
    lua::Userdata::pushField(L, worldIndex, kSenses);
    if (!lua_isnil(L, -1)) {
        lua_pushnil(L);
        lua::Userdata::setField(L, worldIndex, kSenses, -1);
        lua_pop(L, 1);

        const std::shared_ptr<ScriptedSenses2D> senses = lua::Userdata::checkShared<ScriptedSenses2D>(L, -1);
        senses->senses.destroy();
        lua::ai::SensedPerceptions::dispatch(L, -1, senses->senses);
    }

    lua_pop(L, 1);
}

template <typename Sense> int Senses2DBinding::getPerception(lua_State* L) {
    static_cast<void>(lua::Userdata::check<Sense>(L, 1));
    lua::Userdata::pushField(L, 1, "perception");
    return 1;
}

// The perception of the sense stays until the next step of the world, whose listeners hear it lose what the sense saw.
template <typename Sense> int Senses2DBinding::destroy(lua_State* L) {
    Sense& scripted = lua::Userdata::check<Sense>(L, 1);
    const bool ending = scripted.sense.isValid();
    scripted.sense.destroy();

    lua::Userdata::pushField(L, 1, "world");
    const int world = lua_gettop(L);
    lua::KeptObjects::release(L, world, 1);
    if (ending) {
        lua::Userdata::pushField(L, world, kSenses);
        lua::Userdata::pushField(L, 1, "perception");
        lua::ai::SensedPerceptions::hold(L, -2, -1);
    }

    return 0;
}

template <typename Sense> int Senses2DBinding::isValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Sense>(L, 1).sense.isValid());
    return 1;
}

template <typename Sense> int Senses2DBinding::getEnabled(lua_State* L) {
    lua::Stack::push(L, check<Sense>(L).sense.getOptions().enabled);
    return 1;
}

template <typename Sense> int Senses2DBinding::setEnabled(lua_State* L) {
    check<Sense>(L).sense.setEnabled(lua::Stack::read<bool>(L, 3));
    return 0;
}

template <typename Sense> int Senses2DBinding::getRange(lua_State* L) {
    lua::Stack::push(L, check<Sense>(L).sense.getOptions().range);
    return 1;
}

template <typename Sense> int Senses2DBinding::setRange(lua_State* L) {
    check<Sense>(L).sense.setRange(lua::Stack::read<float>(L, 3));
    return 0;
}

template <typename Sense> int Senses2DBinding::getMask(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check<Sense>(L).sense.getOptions().mask));
    return 1;
}

template <typename Sense> int Senses2DBinding::setMask(lua_State* L) {
    check<Sense>(L).sense.setMask(CollisionShape2DBinding::readCategories(L, 3, "a 2D sense", "mask"));
    return 0;
}

template <typename Sense> int Senses2DBinding::getOccluders(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check<Sense>(L).sense.getOptions().occluders));
    return 1;
}

template <typename Sense> int Senses2DBinding::setOccluders(lua_State* L) {
    check<Sense>(L).sense.setOccluders(CollisionShape2DBinding::readCategories(L, 3, "a 2D sense", "occluders"));
    return 0;
}

int Senses2DBinding::getAngle(lua_State* L) {
    lua::Stack::push(L, check<Sight>(L).sense.getOptions().angle);
    return 1;
}

int Senses2DBinding::setAngle(lua_State* L) {
    check<Sight>(L).sense.setAngle(lua::Stack::read<float>(L, 3));
    return 0;
}

int Senses2DBinding::getLoseRange(lua_State* L) {
    const Sight2D& sight = check<Sight>(L).sense;
    lua::Stack::push(L, sight.getOptions().loseRange.value_or(sight.getOptions().range));
    return 1;
}

int Senses2DBinding::setLoseRange(lua_State* L) {
    check<Sight>(L).sense.setLoseRange(lua_isnil(L, 3) ? std::nullopt : std::optional(lua::Stack::read<float>(L, 3)));
    return 0;
}

int Senses2DBinding::getEye(lua_State* L) {
    lua::Stack::push(L, check<Sight>(L).sense.getOptions().eye);
    return 1;
}

int Senses2DBinding::setEye(lua_State* L) {
    check<Sight>(L).sense.setEye(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Senses2DBinding::getForward(lua_State* L) {
    lua::Stack::push(L, check<Sight>(L).sense.getOptions().forward);
    return 1;
}

int Senses2DBinding::setForward(lua_State* L) {
    check<Sight>(L).sense.setForward(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

// Returns the bodies in view after the last step as a list.
int Senses2DBinding::getVisible(lua_State* L) {
    const std::span<const Body2D> visible = check<Sight>(L).sense.getVisible();
    lua::Userdata::pushField(L, 1, "world");
    const int world = lua_gettop(L);
    lua_createtable(L, static_cast<int>(visible.size()), 0);
    for (std::size_t index = 0; index < visible.size(); ++index) {
        Physics2DBinding::push(L, world, visible[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
    return 1;
}

// Draws the cone and the lines to the bodies in view on the current canvas with `debugDraw([order])`.
int Senses2DBinding::debugDraw(lua_State* L) {
    const Sight2D& sight = check<Sight>(L).sense;
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::graphics2d::DebugDraw2D drawing(engine.getService<haylen::graphics2d::Renderer2D>(), *engine.getService<haylen::text::FontLibrary>().getDefaultFont(), lua::TypeConverter2D::readDrawOrder(L, 2));
    sight.debugDraw(drawing.getClient());
    return 0;
}

int Senses2DBinding::getEar(lua_State* L) {
    lua::Stack::push(L, check<Hearing>(L).sense.getOptions().ear);
    return 1;
}

int Senses2DBinding::setEar(lua_State* L) {
    check<Hearing>(L).sense.setEar(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Senses2DBinding::getOcclusion(lua_State* L) {
    lua::Stack::push(L, check<Hearing>(L).sense.getOptions().occlusion);
    return 1;
}

int Senses2DBinding::setOcclusion(lua_State* L) {
    check<Hearing>(L).sense.setOcclusion(lua::Stack::read<float>(L, 3));
    return 0;
}

void Senses2DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedSenses2D>(L).install();
    lua::ClassBuilder<Sight>(L).property("perception", &lua::Binding::native<&getPerception<Sight>>).property("valid", &lua::Binding::native<&isValid<Sight>>).property("enabled", &lua::Binding::native<&getEnabled<Sight>>, &lua::Binding::native<&setEnabled<Sight>>).property("angle", &lua::Binding::native<&getAngle>, &lua::Binding::native<&setAngle>).property("range", &lua::Binding::native<&getRange<Sight>>, &lua::Binding::native<&setRange<Sight>>).property("loseRange", &lua::Binding::native<&getLoseRange>, &lua::Binding::native<&setLoseRange>).property("eye", &lua::Binding::native<&getEye>, &lua::Binding::native<&setEye>).property("forward", &lua::Binding::native<&getForward>, &lua::Binding::native<&setForward>).property("mask", &lua::Binding::native<&getMask<Sight>>, &lua::Binding::native<&setMask<Sight>>).property("occluders", &lua::Binding::native<&getOccluders<Sight>>, &lua::Binding::native<&setOccluders<Sight>>).property("visible", &lua::Binding::native<&getVisible>).function("debugDraw", &lua::Binding::native<&debugDraw>).function("destroy", &lua::Binding::native<&destroy<Sight>>).install();
    lua::ClassBuilder<Hearing>(L).property("perception", &lua::Binding::native<&getPerception<Hearing>>).property("valid", &lua::Binding::native<&isValid<Hearing>>).property("enabled", &lua::Binding::native<&getEnabled<Hearing>>, &lua::Binding::native<&setEnabled<Hearing>>).property("range", &lua::Binding::native<&getRange<Hearing>>, &lua::Binding::native<&setRange<Hearing>>).property("ear", &lua::Binding::native<&getEar>, &lua::Binding::native<&setEar>).property("mask", &lua::Binding::native<&getMask<Hearing>>, &lua::Binding::native<&setMask<Hearing>>).property("occlusion", &lua::Binding::native<&getOcclusion>, &lua::Binding::native<&setOcclusion>).property("occluders", &lua::Binding::native<&getOccluders<Hearing>>, &lua::Binding::native<&setOccluders<Hearing>>).function("destroy", &lua::Binding::native<&destroy<Hearing>>).install();
}

} // namespace haylen::lua::physics2d
