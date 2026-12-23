#include "3d/particles/Emitter3DBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <optional>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/particles/Trail3DBinding.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::Emitter3D;

void Emitter3DBinding::readOption(lua_State* L, std::string_view key, Emitter3D::Options& options) {
    if (key == "maxParticles") {
        lua::Table::readValue(L, key, options.maxParticles);
    } else if (key == "cycle") {
        lua::Table::readValue(L, key, options.cycle);
    } else if (key == "duration") {
        lua::Table::readValue(L, key, options.duration);
    } else if (key == "rate") {
        lua::Table::readValue(L, key, options.rate);
    } else if (key == "bursts") {
        readBursts(L, options);
    } else if (key == "shape") {
        lua::Table::readValue(L, key, options.shape);
    } else if (key == "radius") {
        lua::Table::readValue(L, key, options.radius);
    } else if (key == "size") {
        lua::Table::readValue(L, key, options.size);
    } else if (key == "angle") {
        lua::Table::readValue(L, key, options.angle);
    } else if (key == "space") {
        lua::Table::readValue(L, key, options.space);
    } else if (key == "lifetime") {
        lua::Table::readValue(L, key, options.lifetime);
    } else if (key == "speed") {
        lua::Table::readValue(L, key, options.speed);
    } else if (key == "gravity") {
        lua::Table::readValue(L, key, options.gravity);
    } else if (key == "drag") {
        lua::Table::readValue(L, key, options.drag);
    } else if (key == "inheritVelocity") {
        lua::Table::readValue(L, key, options.inheritVelocity);
    } else if (key == "startSize") {
        lua::Table::readValue(L, key, options.startSize);
    } else if (key == "endSize") {
        lua::Table::readValue(L, key, options.endSize);
    } else if (key == "rotation") {
        lua::Table::readValue(L, key, options.rotation);
    } else if (key == "spin") {
        lua::Table::readValue(L, key, options.spin);
    } else if (key == "startColor") {
        lua::Table::readValue(L, key, options.startColor);
    } else {
        lua::Table::readValue(L, key, options.endColor);
    }
}

// Reads the list of bursts on top of the stack, each a table of its time, count, cycles and interval.
void Emitter3DBinding::readBursts(lua_State* L, Emitter3D::Options& options) {
    lua::Table::requireType(L, "bursts", LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    options.bursts.clear();
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_rawgeti(L, -1, place);
        lua::Table::requireItemType(L, "bursts", place, LUA_TTABLE);
        const lua::Options fields(L, -1, {kBurstFields});
        Emitter3D::Burst burst;
        fields.read("time", burst.time);
        fields.read("count", burst.count);
        fields.read("cycles", burst.cycles);
        fields.read("interval", burst.interval);
        options.bursts.push_back(burst);
        lua_pop(L, 1);
    }
}

// The options start from the ones given, so a change keeps every option it leaves out.
Emitter3D::Options Emitter3DBinding::readOptions(lua_State* L, int index, Emitter3D::Options options) {
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    lua::Table::readFields(L, index, kFields, {}, [L, &options](std::string_view key) {
        readOption(L, key, options);
    });
    // clang-format on
    return options;
}

int Emitter3DBinding::newEmitter(lua_State* L) {
    const auto seed = lua_isnoneornil(L, 2) ? std::uint64_t{0} : static_cast<std::uint64_t>(luaL_checkinteger(L, 2));
    lua::Userdata::emplace<Emitter3D>(L, readOptions(L, 1, {}), seed);
    return 1;
}

int Emitter3DBinding::newQuadMesh(lua_State* L) {
    lua::Userdata::emplace<haylen::graphics3d::Mesh3D>(L, haylen::graphics3d::Mesh3D::create(lua::Runtime::getEngine(L).getGraphics(), Emitter3D::makeQuad(), {.contour = false}));
    return 1;
}

int Emitter3DBinding::update(lua_State* L) {
    lua::Userdata::check<Emitter3D>(L, 1).update(lua::Stack::read<float>(L, 2));
    return 0;
}

// A burst is an effect that a rollback cannot take back, so the steps that the snapshots play again hold it, as the audio holds the sounds that start in them.
int Emitter3DBinding::burst(lua_State* L) {
    const lua_Integer count = luaL_checkinteger(L, 2);
    luaL_argcheck(L, count >= 0, 2, "a count of 0 or more expected");
    Emitter3D& emitter = lua::Userdata::check<Emitter3D>(L, 1);
    if (lua::Runtime::getEngine(L).getSnapshots().isResimulating()) {
        return 0;
    }

    emitter.burst(static_cast<std::size_t>(count));
    return 0;
}

int Emitter3DBinding::clear(lua_State* L) {
    lua::Userdata::check<Emitter3D>(L, 1).clear();
    return 0;
}

int Emitter3DBinding::restart(lua_State* L) {
    lua::Userdata::check<Emitter3D>(L, 1).restart();
    return 0;
}

int Emitter3DBinding::setOptions(lua_State* L) {
    Emitter3D& emitter = lua::Userdata::check<Emitter3D>(L, 1);
    emitter.setOptions(readOptions(L, 2, emitter.getOptions()));
    return 0;
}

int Emitter3DBinding::writeTo(lua_State* L) {
    Emitter3D& emitter = lua::Userdata::check<Emitter3D>(L, 1);
    const haylen::graphics3d::MeshInstance3D instance = lua::Userdata::check<haylen::graphics3d::MeshInstance3D>(L, 2);
    std::optional<haylen::math::Vec3> eye;
    if (!lua_isnoneornil(L, 3)) {
        eye = lua::Stack::read<haylen::math::Vec3>(L, 3);
    }

    haylen::graphics3d::RenderWorld3D& world = lua::graphics3d::RenderWorld3DBinding::pushWorldOf(L, 2);
    emitter.writeTo(world, instance, eye);
    return 0;
}

int Emitter3DBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Emitter3D>(L, 1).position);
    return 1;
}

int Emitter3DBinding::setPosition(lua_State* L) {
    lua::Userdata::check<Emitter3D>(L, 1).position = lua::Stack::read<haylen::math::Vec3>(L, 3);
    return 0;
}

int Emitter3DBinding::getRotation(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Emitter3D>(L, 1).rotation);
    return 1;
}

int Emitter3DBinding::setRotation(lua_State* L) {
    lua::Userdata::check<Emitter3D>(L, 1).rotation = lua::Stack::read<haylen::math::Quat>(L, 3);
    return 0;
}

int Emitter3DBinding::getEmitting(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<Emitter3D>(L, 1).emitting ? 1 : 0);
    return 1;
}

int Emitter3DBinding::setEmitting(lua_State* L) {
    lua::Userdata::check<Emitter3D>(L, 1).emitting = lua_toboolean(L, 3) != 0;
    return 0;
}

int Emitter3DBinding::count(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<Emitter3D>(L, 1).getCount()));
    return 1;
}

int Emitter3DBinding::alive(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<Emitter3D>(L, 1).isAlive() ? 1 : 0);
    return 1;
}

int Emitter3DBinding::cycleTime(lua_State* L) {
    lua_pushnumber(L, lua::Userdata::check<Emitter3D>(L, 1).getCycleTime());
    return 1;
}

int Emitter3DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newEmitter", &lua::Binding::native<&newEmitter>},
        {"newQuadMesh", &lua::Binding::native<&newQuadMesh>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    Trail3DBinding::addFunctions(L);
    return 1;
}

void Emitter3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Emitter3D>(L).function("update", &lua::Binding::native<&update>).function("burst", &lua::Binding::native<&burst>).function("clear", &lua::Binding::native<&clear>).function("restart", &lua::Binding::native<&restart>).function("setOptions", &lua::Binding::native<&setOptions>).function("writeTo", &lua::Binding::native<&writeTo>).property("position", &lua::Binding::native<&getPosition>, &lua::Binding::native<&setPosition>).property("rotation", &lua::Binding::native<&getRotation>, &lua::Binding::native<&setRotation>).property("emitting", &lua::Binding::native<&getEmitting>, &lua::Binding::native<&setEmitting>).property("count", &lua::Binding::native<&count>).property("alive", &lua::Binding::native<&alive>).property("cycleTime", &lua::Binding::native<&cycleTime>).install();
    Trail3DBinding::install(L);
    lua::Binding::preload(L, "haylen.particles3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::particles3d
