#include "3d/particles/Trail3DBinding.hpp"

#include <lua.hpp>

#include <array>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::Trail3D;

void Trail3DBinding::readOption(lua_State* L, std::string_view key, Trail3D::Options& options) {
    if (key == "maxPoints") {
        lua::Table::readValue(L, key, options.maxPoints);
    } else if (key == "lifetime") {
        lua::Table::readValue(L, key, options.lifetime);
    } else if (key == "minDistance") {
        lua::Table::readValue(L, key, options.minDistance);
    } else if (key == "startWidth") {
        lua::Table::readValue(L, key, options.startWidth);
    } else if (key == "endWidth") {
        lua::Table::readValue(L, key, options.endWidth);
    } else if (key == "startColor") {
        lua::Table::readValue(L, key, options.startColor);
    } else if (key == "endColor") {
        lua::Table::readValue(L, key, options.endColor);
    } else if (key == "textureMode") {
        lua::Table::readValue(L, key, options.textureMode);
    } else if (key == "tileLength") {
        lua::Table::readValue(L, key, options.tileLength);
    } else if (key == "facing") {
        lua::Table::readValue(L, key, options.facing);
    } else {
        lua::Table::readValue(L, key, options.alignment);
    }
}

// The options start from the ones given, so a change keeps every option it leaves out.
Trail3D::Options Trail3DBinding::readOptions(lua_State* L, int index, Trail3D::Options options) {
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

int Trail3DBinding::newTrail(lua_State* L) {
    lua::Userdata::emplace<Trail3D>(L, lua::Runtime::getEngine(L).getGraphics(), readOptions(L, 1, {}));
    return 1;
}

int Trail3DBinding::update(lua_State* L) {
    Trail3D& trail = lua::Userdata::check<Trail3D>(L, 1);
    trail.update(lua::Stack::read<float>(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3));
    trail.upload(lua::Runtime::getEngine(L).getGraphics());
    return 0;
}

int Trail3DBinding::clear(lua_State* L) {
    Trail3D& trail = lua::Userdata::check<Trail3D>(L, 1);
    trail.clear();
    trail.upload(lua::Runtime::getEngine(L).getGraphics());
    return 0;
}

int Trail3DBinding::setOptions(lua_State* L) {
    Trail3D& trail = lua::Userdata::check<Trail3D>(L, 1);
    trail.setOptions(readOptions(L, 2, trail.getOptions()));
    return 0;
}

int Trail3DBinding::mesh(lua_State* L) {
    lua::Userdata::emplace<haylen::graphics3d::Mesh3D>(L, lua::Userdata::check<Trail3D>(L, 1).getMesh());
    return 1;
}

int Trail3DBinding::pointCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<Trail3D>(L, 1).getPointCount()));
    return 1;
}

int Trail3DBinding::getEmitting(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<Trail3D>(L, 1).emitting ? 1 : 0);
    return 1;
}

int Trail3DBinding::setEmitting(lua_State* L) {
    lua::Userdata::check<Trail3D>(L, 1).emitting = lua_toboolean(L, 3) != 0;
    return 0;
}

void Trail3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newTrail", &lua::Binding::native<&newTrail>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void Trail3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Trail3D>(L).function("update", &lua::Binding::native<&update>).function("clear", &lua::Binding::native<&clear>).function("setOptions", &lua::Binding::native<&setOptions>).property("mesh", &lua::Binding::native<&mesh>).property("pointCount", &lua::Binding::native<&pointCount>).property("emitting", &lua::Binding::native<&getEmitting>, &lua::Binding::native<&setEmitting>).install();
}

} // namespace haylen::lua::particles3d
