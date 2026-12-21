#include "3d/physics/Senses3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "3d/physics/BodyBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/ScriptedBody3D.hpp"
#include "ai/PerceptionBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Segment3D.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::Body;
using haylen::physics3d::Hearing3D;
using haylen::physics3d::Sight3D;

template <typename Sense> Sense& Senses3DBinding::check(lua_State* L) {
    Sense& scripted = lua::Userdata::check<Sense>(L, 1);
    if (!scripted.sense.isValid()) {
        luaL_error(L, "The 3D sense was destroyed.");
    }

    return scripted;
}

std::shared_ptr<ScriptedSenses3D> Senses3DBinding::pushSenses(lua_State* L, int worldIndex) {
    const int world = lua_absindex(L, worldIndex);
    lua_getiuservalue(L, world, 1);
    if (lua_getfield(L, -1, "senses") != LUA_TNIL) {
        lua_remove(L, -2);
        return lua::Userdata::checkShared<ScriptedSenses3D>(L, -1);
    }

    lua_pop(L, 1);
    auto senses = std::make_shared<ScriptedSenses3D>(lua::Userdata::checkShared<haylen::physics3d::World>(L, world));
    lua::Userdata::emplace<ScriptedSenses3D>(L, senses);

    // The perceptions of the senses by their address, which the dispatch after a step reads, with weak values, so a perception goes with its last sense.
    lua_newtable(L);
    lua_createtable(L, 0, 1);
    lua_pushliteral(L, "v");
    lua_setfield(L, -2, "__mode");
    lua_setmetatable(L, -2);
    lua::Userdata::setField(L, -2, "perceptions", -1);
    lua_pop(L, 1);

    lua_pushvalue(L, -1);
    lua_setfield(L, -3, "senses");
    lua_remove(L, -2);
    return senses;
}

std::shared_ptr<haylen::ai::Perception> Senses3DBinding::pushPerception(lua_State* L, int index) {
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

int Senses3DBinding::resolve(lua_State* L) {
    if (lua_isinteger(L, 1)) {
        haylen::physics3d::World& world = lua::Userdata::check<haylen::physics3d::World>(L, lua_upvalueindex(1));
        const auto key = static_cast<std::uint64_t>(lua_tointeger(L, lua_upvalueindex(2)));
        const Body body{&world, key, static_cast<std::uint32_t>(lua_tointeger(L, 1))};
        if (!body.isValid()) {
            lua_pushnil(L);
            return 1;
        }

        Physics3DBinding::pushBody(L, lua_upvalueindex(1), body);
        return 1;
    }

    const Body& body = lua::Userdata::check<ScriptedBody3D>(L, 1).body;
    lua_pushinteger(L, static_cast<lua_Integer>(body.getId()));
    return 1;
}

void Senses3DBinding::bindSense(lua_State* L, int worldIndex, int sensesIndex, int perceptionIndex) {
    const int sense = lua_gettop(L);
    lua_createtable(L, 0, 2);
    lua_pushvalue(L, worldIndex);
    lua_setfield(L, -2, "world");
    lua_pushvalue(L, perceptionIndex);
    lua_setfield(L, -2, "perception");
    lua_setiuservalue(L, sense, 1);

    lua_pushvalue(L, worldIndex);
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<ScriptedBody3D>(L, 1).body.getWorldKey()));
    lua_pushcclosure(L, &lua::Binding::native<&resolve>, 2);
    lua::ai::PerceptionBinding::attach(L, perceptionIndex, worldIndex, -1, false);
    lua_pop(L, 1);

    lua::Userdata::pushField(L, sensesIndex, "perceptions");
    lua_pushlightuserdata(L, &lua::Userdata::check<haylen::ai::Perception>(L, perceptionIndex));
    lua_pushvalue(L, perceptionIndex);
    lua_rawset(L, -3);
    lua_pop(L, 1);
}

// Makes a sight on a body with `newSight(body, {perception, angle, range, loseRange, eye, forward, mask, occluders, enabled})`.
int Senses3DBinding::newSight(lua_State* L) {
    const Body body = lua::Userdata::check<ScriptedBody3D>(L, 1).body;
    lua_getiuservalue(L, 1, 1);
    const int world = lua_gettop(L);
    const std::shared_ptr<ScriptedSenses3D> senses = pushSenses(L, world);
    const int sensesIndex = lua_gettop(L);

    Sight3D::Options options;
    options.body = body;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kSightFields});
        lua::Table::readField(L, 2, "angle", options.angle);
        lua::Table::readField(L, 2, "range", options.range);
        lua::Table::readField(L, 2, "eye", options.eye);
        lua::Table::readField(L, 2, "forward", options.forward);
        lua::Table::readField(L, 2, "enabled", options.enabled);
        if (lua_getfield(L, 2, "loseRange") != LUA_TNIL) {
            options.loseRange = lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
            options.mask = BodyBinding::readCategories(L, -1, "sight", "mask");
        }
        lua_pop(L, 1);
        if (lua_getfield(L, 2, "occluders") != LUA_TNIL) {
            options.occluders = BodyBinding::readCategories(L, -1, "sight", "occluders");
        }
        lua_pop(L, 1);
    }

    options.perception = pushPerception(L, 2);
    const int perception = lua_gettop(L);
    lua::Userdata::emplace<Sight>(L, senses, std::move(options));
    bindSense(L, world, sensesIndex, perception);
    return 1;
}

// Makes a hearing on a body with `newHearing(body, {perception, range, ear, mask, occlusion, occluders, enabled})`.
int Senses3DBinding::newHearing(lua_State* L) {
    const Body body = lua::Userdata::check<ScriptedBody3D>(L, 1).body;
    lua_getiuservalue(L, 1, 1);
    const int world = lua_gettop(L);
    const std::shared_ptr<ScriptedSenses3D> senses = pushSenses(L, world);
    const int sensesIndex = lua_gettop(L);

    Hearing3D::Options options;
    options.body = body;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kHearingFields});
        lua::Table::readField(L, 2, "range", options.range);
        lua::Table::readField(L, 2, "ear", options.ear);
        lua::Table::readField(L, 2, "occlusion", options.occlusion);
        lua::Table::readField(L, 2, "enabled", options.enabled);
        if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
            options.mask = BodyBinding::readCategories(L, -1, "hearing", "mask");
        }
        lua_pop(L, 1);
        if (lua_getfield(L, 2, "occluders") != LUA_TNIL) {
            options.occluders = BodyBinding::readCategories(L, -1, "hearing", "occluders");
        }
        lua_pop(L, 1);
    }

    options.perception = pushPerception(L, 2);
    const int perception = lua_gettop(L);
    lua::Userdata::emplace<Hearing>(L, senses, std::move(options));
    bindSense(L, world, sensesIndex, perception);
    return 1;
}

// Reports a noise with `world:reportNoise(position, {range = 10, loudness = 1, source, team})`, which the hearings of the world hear in its next step.
int Senses3DBinding::reportNoise(lua_State* L) {
    static_cast<void>(lua::Userdata::check<haylen::physics3d::World>(L, 1));
    haylen::physics3d::Senses3D::Noise noise;
    noise.position = lua::Stack::read<haylen::math::Vec3>(L, 2);
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {kNoiseFields});
        lua::Table::readField(L, 3, "range", noise.range);
        lua::Table::readField(L, 3, "loudness", noise.loudness);
        if (lua_getfield(L, 3, "source") != LUA_TNIL) {
            noise.source = lua::Userdata::check<ScriptedBody3D>(L, -1).body;
        }
        lua_pop(L, 1);
        if (lua_getfield(L, 3, "team") != LUA_TNIL) {
            noise.team = BodyBinding::readCategories(L, -1, "noise", "team");
        }
        lua_pop(L, 1);
    }

    const std::shared_ptr<ScriptedSenses3D> senses = pushSenses(L, 1);
    senses->senses.reportNoise(noise);
    return 0;
}

void Senses3DBinding::dispatch(lua_State* L, int worldIndex) {
    const int world = lua_absindex(L, worldIndex);
    lua_getiuservalue(L, world, 1);
    if (lua_getfield(L, -1, "senses") == LUA_TNIL) {
        lua_pop(L, 2);
        return;
    }

    const std::shared_ptr<ScriptedSenses3D> senses = lua::Userdata::checkShared<ScriptedSenses3D>(L, -1);
    lua::Userdata::pushField(L, -1, "perceptions");
    const int perceptions = lua_gettop(L);

    // The perceptions of the senses change only in a step, which a listener may start, so the loop reads them by index while there are as many.
    const std::size_t count = senses->senses.getPerceptions().size();
    for (std::size_t index = 0; index < count && index < senses->senses.getPerceptions().size(); ++index) {
        lua_pushlightuserdata(L, senses->senses.getPerceptions()[index]);
        if (lua_rawget(L, perceptions) != LUA_TNIL) {
            lua::ai::PerceptionBinding::dispatch(L, -1);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 3);
}

template <typename Sense> int Senses3DBinding::getPerception(lua_State* L) {
    static_cast<void>(lua::Userdata::check<Sense>(L, 1));
    lua::Userdata::pushField(L, 1, "perception");
    return 1;
}

template <typename Sense> int Senses3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<Sense>(L, 1).sense.destroy();
    return 0;
}

template <typename Sense> int Senses3DBinding::isValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Sense>(L, 1).sense.isValid());
    return 1;
}

template <typename Sense> int Senses3DBinding::getEnabled(lua_State* L) {
    lua::Stack::push(L, check<Sense>(L).sense.getOptions().enabled);
    return 1;
}

template <typename Sense> int Senses3DBinding::setEnabled(lua_State* L) {
    check<Sense>(L).sense.setEnabled(lua::Stack::read<bool>(L, 3));
    return 0;
}

template <typename Sense> int Senses3DBinding::getRange(lua_State* L) {
    lua::Stack::push(L, check<Sense>(L).sense.getOptions().range);
    return 1;
}

template <typename Sense> int Senses3DBinding::setRange(lua_State* L) {
    check<Sense>(L).sense.setRange(lua::Stack::read<float>(L, 3));
    return 0;
}

template <typename Sense> int Senses3DBinding::getMask(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check<Sense>(L).sense.getOptions().mask));
    return 1;
}

template <typename Sense> int Senses3DBinding::setMask(lua_State* L) {
    check<Sense>(L).sense.setMask(BodyBinding::readCategories(L, 3, "sense", "mask"));
    return 0;
}

template <typename Sense> int Senses3DBinding::getOccluders(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check<Sense>(L).sense.getOptions().occluders));
    return 1;
}

template <typename Sense> int Senses3DBinding::setOccluders(lua_State* L) {
    check<Sense>(L).sense.setOccluders(BodyBinding::readCategories(L, 3, "sense", "occluders"));
    return 0;
}

int Senses3DBinding::getAngle(lua_State* L) {
    lua::Stack::push(L, check<Sight>(L).sense.getOptions().angle);
    return 1;
}

int Senses3DBinding::setAngle(lua_State* L) {
    check<Sight>(L).sense.setAngle(lua::Stack::read<float>(L, 3));
    return 0;
}

int Senses3DBinding::getLoseRange(lua_State* L) {
    const Sight3D& sight = check<Sight>(L).sense;
    lua::Stack::push(L, sight.getOptions().loseRange.value_or(sight.getOptions().range));
    return 1;
}

int Senses3DBinding::setLoseRange(lua_State* L) {
    check<Sight>(L).sense.setLoseRange(lua_isnil(L, 3) ? std::nullopt : std::optional(lua::Stack::read<float>(L, 3)));
    return 0;
}

int Senses3DBinding::getEye(lua_State* L) {
    lua::Stack::push(L, check<Sight>(L).sense.getOptions().eye);
    return 1;
}

int Senses3DBinding::setEye(lua_State* L) {
    check<Sight>(L).sense.setEye(lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

int Senses3DBinding::getForward(lua_State* L) {
    lua::Stack::push(L, check<Sight>(L).sense.getOptions().forward);
    return 1;
}

int Senses3DBinding::setForward(lua_State* L) {
    check<Sight>(L).sense.setForward(lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

// Returns the bodies in view after the last step as a list.
int Senses3DBinding::getVisible(lua_State* L) {
    const std::span<const Body> visible = check<Sight>(L).sense.getVisible();
    lua::Userdata::pushField(L, 1, "world");
    const int world = lua_gettop(L);
    lua_createtable(L, static_cast<int>(visible.size()), 0);
    for (std::size_t index = 0; index < visible.size(); ++index) {
        Physics3DBinding::pushBody(L, world, visible[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
    return 1;
}

// Writes the outline of the cone and the lines to the bodies in view into a new float buffer with `debugLines([rimSegments])`, six numbers for each line.
int Senses3DBinding::debugLines(lua_State* L) {
    const Sight3D& sight = check<Sight>(L).sense;
    std::vector<haylen::math::Segment3D> lines;
    sight.getDebugLines(lines, lua_isnoneornil(L, 2) ? std::size_t{24} : lua::Stack::read<std::size_t>(L, 2));
    auto buffer = std::make_shared<haylen::core::FloatBuffer>(lines.size() * 6);
    const std::span<float> values = buffer->getValues();
    for (std::size_t index = 0; index < lines.size(); ++index) {
        const std::array<float, 6> numbers{lines[index].start.x, lines[index].start.y, lines[index].start.z, lines[index].end.x, lines[index].end.y, lines[index].end.z};
        std::ranges::copy(numbers, values.begin() + static_cast<std::ptrdiff_t>(index * 6));
    }
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(buffer));
    return 1;
}

int Senses3DBinding::getEar(lua_State* L) {
    lua::Stack::push(L, check<Hearing>(L).sense.getOptions().ear);
    return 1;
}

int Senses3DBinding::setEar(lua_State* L) {
    check<Hearing>(L).sense.setEar(lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

int Senses3DBinding::getOcclusion(lua_State* L) {
    lua::Stack::push(L, check<Hearing>(L).sense.getOptions().occlusion);
    return 1;
}

int Senses3DBinding::setOcclusion(lua_State* L) {
    check<Hearing>(L).sense.setOcclusion(lua::Stack::read<float>(L, 3));
    return 0;
}

void Senses3DBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&newSight>);
    lua_setfield(L, -2, "newSight");
    lua_pushcfunction(L, &lua::Binding::native<&newHearing>);
    lua_setfield(L, -2, "newHearing");
}

void Senses3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedSenses3D>(L).install();
    lua::ClassBuilder<Sight>(L).property("perception", &lua::Binding::native<&getPerception<Sight>>).property("valid", &lua::Binding::native<&isValid<Sight>>).property("enabled", &lua::Binding::native<&getEnabled<Sight>>, &lua::Binding::native<&setEnabled<Sight>>).property("angle", &lua::Binding::native<&getAngle>, &lua::Binding::native<&setAngle>).property("range", &lua::Binding::native<&getRange<Sight>>, &lua::Binding::native<&setRange<Sight>>).property("loseRange", &lua::Binding::native<&getLoseRange>, &lua::Binding::native<&setLoseRange>).property("eye", &lua::Binding::native<&getEye>, &lua::Binding::native<&setEye>).property("forward", &lua::Binding::native<&getForward>, &lua::Binding::native<&setForward>).property("mask", &lua::Binding::native<&getMask<Sight>>, &lua::Binding::native<&setMask<Sight>>).property("occluders", &lua::Binding::native<&getOccluders<Sight>>, &lua::Binding::native<&setOccluders<Sight>>).property("visible", &lua::Binding::native<&getVisible>).function("debugLines", &lua::Binding::native<&debugLines>).function("destroy", &lua::Binding::native<&destroy<Sight>>).install();
    lua::ClassBuilder<Hearing>(L).property("perception", &lua::Binding::native<&getPerception<Hearing>>).property("valid", &lua::Binding::native<&isValid<Hearing>>).property("enabled", &lua::Binding::native<&getEnabled<Hearing>>, &lua::Binding::native<&setEnabled<Hearing>>).property("range", &lua::Binding::native<&getRange<Hearing>>, &lua::Binding::native<&setRange<Hearing>>).property("ear", &lua::Binding::native<&getEar>, &lua::Binding::native<&setEar>).property("mask", &lua::Binding::native<&getMask<Hearing>>, &lua::Binding::native<&setMask<Hearing>>).property("occlusion", &lua::Binding::native<&getOcclusion>, &lua::Binding::native<&setOcclusion>).property("occluders", &lua::Binding::native<&getOccluders<Hearing>>, &lua::Binding::native<&setOccluders<Hearing>>).function("destroy", &lua::Binding::native<&destroy<Hearing>>).install();
}

} // namespace haylen::lua::physics3d
