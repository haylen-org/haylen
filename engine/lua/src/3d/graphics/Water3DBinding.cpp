#include "3d/graphics/Water3DBinding.hpp"

#include <cstddef>
#include <optional>
#include <utility>

#include "3d/graphics/Billboard3DBinding.hpp"
#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/3d/RenderParts3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "math/GerstnerWaves3DBinding.hpp"
#include "math/WaveSpectrum3DBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Material3D;
using haylen::graphics3d::Water3D;

std::vector<Water3DBinding::Pusher> Water3DBinding::readPushers(lua_State* L, int index) {
    const int list = lua_absindex(L, index);
    luaL_checktype(L, list, LUA_TTABLE);
    std::vector<Pusher> pushers;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, list, item);
        lua::Table::requireItemType(L, "pushers", item, LUA_TTABLE);
        const lua::Options fields(L, lua_gettop(L), {kPusherFields});
        Pusher pusher;
        fields.read("center", pusher.center);
        fields.read("radius", pusher.radius);
        fields.read("depth", pusher.depth);
        pushers.push_back(pusher);
        lua_pop(L, 1);
    }

    return pushers;
}

std::vector<haylen::math::Obb3D> Water3DBinding::readExclusions(lua_State* L, int index) {
    const int list = lua_absindex(L, index);
    luaL_checktype(L, list, LUA_TTABLE);
    std::vector<haylen::math::Obb3D> boxes;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, list, item);
        boxes.push_back(lua::Userdata::check<haylen::math::Obb3D>(L, -1));
        lua_pop(L, 1);
    }

    return boxes;
}

int Water3DBinding::addWater(lua_State* L) {
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFields});

    Water3D::Options options;
    if (fields.push("material")) {
        options.material = lua::Userdata::check<Material3D>(L, -1);
        lua_pop(L, 1);
    }

    if (fields.push("waves")) {
        options.waves = lua::math::GerstnerWaves3DBinding::read(L, -1);
        lua_pop(L, 1);
    }

    if (fields.push("spectrum")) {
        options.spectrum = lua::ValueCheck::inField("spectrum", [L] { return lua::math::WaveSpectrum3DBinding::read(L, -1); });
        lua_pop(L, 1);
    }

    if (fields.push("pushers")) {
        options.pushers = readPushers(L, -1);
        lua_pop(L, 1);
    }

    if (fields.push("exclusions")) {
        options.exclusions = readExclusions(L, -1);
        lua_pop(L, 1);
    }

    fields.read("time", options.time);
    fields.read("origin", options.origin);
    fields.read("detailSize", options.detailSize);
    fields.read("foamLife", options.foamLife);
    return Billboard3DBinding::add(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().createWater(std::move(options)));
}

int Water3DBinding::getMaterial(lua_State* L) {
    lua::Userdata::emplace<Material3D>(L, *lua::Userdata::check<Water3D>(L, 1).getOptions().material);
    return 1;
}

int Water3DBinding::getWaves(lua_State* L) {
    lua::Userdata::emplace<haylen::math::GerstnerWaves3D>(L, lua::Userdata::check<Water3D>(L, 1).getOptions().waves);
    return 1;
}

int Water3DBinding::setWaves(lua_State* L) {
    lua::Userdata::check<Water3D>(L, 1).setWaves(lua::math::GerstnerWaves3DBinding::read(L, 3));
    return 0;
}

int Water3DBinding::getSpectrum(lua_State* L) {
    const std::optional<haylen::math::WaveSpectrum3D>& spectrum = lua::Userdata::check<Water3D>(L, 1).getOptions().spectrum;
    if (!spectrum) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<haylen::math::WaveSpectrum3D>(L, *spectrum);
    return 1;
}

int Water3DBinding::setSpectrum(lua_State* L) {
    Water3D& water = lua::Userdata::check<Water3D>(L, 1);
    if (lua_isnil(L, 3)) {
        water.setSpectrum(std::nullopt);
        return 0;
    }

    water.setSpectrum(lua::math::WaveSpectrum3DBinding::read(L, 3));
    return 0;
}

int Water3DBinding::getTime(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Water3D>(L, 1).getOptions().time);
    return 1;
}

int Water3DBinding::setTime(lua_State* L) {
    lua::Userdata::check<Water3D>(L, 1).setTime(lua::Stack::read<std::optional<double>>(L, 3));
    return 0;
}

int Water3DBinding::getOrigin(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Water3D>(L, 1).getOptions().origin);
    return 1;
}

int Water3DBinding::setOrigin(lua_State* L) {
    lua::Userdata::check<Water3D>(L, 1).setOrigin(lua::Stack::read<haylen::math::DVec3>(L, 3));
    return 0;
}

int Water3DBinding::getPushers(lua_State* L) {
    const std::vector<Pusher>& pushers = lua::Userdata::check<Water3D>(L, 1).getOptions().pushers;
    lua_createtable(L, static_cast<int>(pushers.size()), 0);
    for (std::size_t index = 0; index < pushers.size(); ++index) {
        lua_createtable(L, 0, static_cast<int>(kPusherFields.size()));
        lua::Stack::push(L, pushers[index].center);
        lua_setfield(L, -2, "center");
        lua::Stack::push(L, pushers[index].radius);
        lua_setfield(L, -2, "radius");
        lua::Stack::push(L, pushers[index].depth);
        lua_setfield(L, -2, "depth");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Water3DBinding::setPushers(lua_State* L) {
    lua::Userdata::check<Water3D>(L, 1).setPushers(readPushers(L, 3));
    return 0;
}

int Water3DBinding::getExclusions(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Water3D>(L, 1).getOptions().exclusions);
    return 1;
}

int Water3DBinding::setExclusions(lua_State* L) {
    lua::Userdata::check<Water3D>(L, 1).setExclusions(readExclusions(L, 3));
    return 0;
}

int Water3DBinding::getDetailSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Water3D>(L, 1).getOptions().detailSize);
    return 1;
}

int Water3DBinding::getFoamLife(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Water3D>(L, 1).getOptions().foamLife);
    return 1;
}

int Water3DBinding::getDetailHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Water3D>(L, 1).getDetailHeight());
    return 1;
}

// Returns how each part of the water that depends on the device runs with `water:support()`.
int Water3DBinding::support(lua_State* L) {
    const Water3D& water = lua::Userdata::check<Water3D>(L, 1);
    const auto& names = haylen::core::EnumNames<Water3D::Feature>::kNames;
    lua_createtable(L, 0, static_cast<int>(names.size()));
    for (const auto& [name, feature] : names) {
        lua::Stack::push(L, name);
        ViewEffect3DBinding::pushSupport(L, water.getSupport(feature));
        lua_rawset(L, -3);
    }

    return 1;
}

void Water3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Water3D> builder(L);
    builder.property("material", &lua::Binding::native<&getMaterial>);
    builder.property("waves", &lua::Binding::native<&getWaves>, &lua::Binding::native<&setWaves>);
    builder.property("spectrum", &lua::Binding::native<&getSpectrum>, &lua::Binding::native<&setSpectrum>);
    builder.property("time", &lua::Binding::native<&getTime>, &lua::Binding::native<&setTime>);
    builder.property("origin", &lua::Binding::native<&getOrigin>, &lua::Binding::native<&setOrigin>);
    builder.property("pushers", &lua::Binding::native<&getPushers>, &lua::Binding::native<&setPushers>);
    builder.property("exclusions", &lua::Binding::native<&getExclusions>, &lua::Binding::native<&setExclusions>);
    builder.property("detailSize", &lua::Binding::native<&getDetailSize>);
    builder.property("foamLife", &lua::Binding::native<&getFoamLife>);
    builder.property("detailHeight", &lua::Binding::native<&getDetailHeight>);
    builder.function("support", &lua::Binding::native<&support>);
    Billboard3DBinding::addValid<Water3D>(builder);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Water3D>>).install();
    lua::RenderParts3D::add<Water3D>(L);
}

} // namespace haylen::lua::graphics3d
