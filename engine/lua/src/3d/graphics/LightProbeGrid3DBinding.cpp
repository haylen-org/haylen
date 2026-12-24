#include "3d/graphics/LightProbeGrid3DBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <type_traits>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/lighting/LightHarmonics3DBinding.hpp"
#include "3d/lighting/LightProbes3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::LightProbeGridInstance3D;
using haylen::graphics3d::RenderWorld3D;
using haylen::lighting3d::LightProbeGrid3D;
using haylen::lighting3d::LightProbes3D;

LightProbeGrid3D LightProbeGrid3DBinding::readOptions(lua_State* L, int index) {
    LightProbeGrid3D options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kFields});
    fields.read("position", options.position);
    fields.read("rotation", options.rotation);
    fields.read("size", options.size);
    if (fields.push("counts")) {
        options.counts = LightProbes3D::readCounts(lua::Stack::read<haylen::math::Vec3>(L, -1));
        lua_pop(L, 1);
    }

    fields.read("blendDistance", options.blendDistance);
    fields.read("normalBias", options.normalBias);
    fields.read("intensity", options.intensity);
    fields.read("priority", options.priority);
    fields.read("resolution", options.resolution);
    fields.read("update", options.update);
    fields.read("updateInterval", options.updateInterval);
    fields.read("probesPerFrame", options.probesPerFrame);
    fields.read("bounces", options.bounces);
    fields.read("levels", options.levels);
    fields.read("raysPerProbe", options.raysPerProbe);
    fields.read("hysteresis", options.hysteresis);
    fields.read("layers", options.layers);
    fields.read("captureLayers", options.captureLayers);
    fields.read("nearPlane", options.nearPlane);
    fields.read("farPlane", options.farPlane);
    fields.read("clearColor", options.clearColor);
    fields.read("visible", options.visible);
    if (fields.push("probes")) {
        options.probes = lua::Stack::read<LightProbes3D>(L, -1);
        lua_pop(L, 1);
    }

    return options;
}

// Adds a grid of light probes with `world:addLightProbeGrid([options])`, whose options are the properties of a grid.
int LightProbeGrid3DBinding::addLightProbeGrid(lua_State* L) {
    RenderWorld3D& world = lua::Userdata::check<RenderWorld3D>(L, 1);
    const LightProbeGridInstance3D grid = world.addLightProbeGrid(readOptions(L, 2));
    lua::Userdata::emplace<LightProbeGridInstance3D>(L, grid);
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

int LightProbeGrid3DBinding::removeLightProbeGrid(lua_State* L) {
    RenderWorld3D& world = lua::Userdata::check<RenderWorld3D>(L, 1);
    const LightProbeGridInstance3D grid = lua::Userdata::check<LightProbeGridInstance3D>(L, 2);
    lua::Userdata::pushField(L, 2, "world");
    if (lua_rawequal(L, -1, 1) == 0) {
        throw std::runtime_error("This grid of light probes belongs to another render world.");
    }

    world.removeLightProbeGrid(grid);
    return 0;
}

int LightProbeGrid3DBinding::sampleLightProbes(lua_State* L) {
    const RenderWorld3D& world = lua::Userdata::check<RenderWorld3D>(L, 1);
    std::uint32_t layers = 0xFFFFFFFFU;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kSampleFields})) {
        fields->read("layers", layers);
    }

    const RenderWorld3D::LightProbeSample sample = world.sampleLightProbes(lua::Stack::read<haylen::math::Vec3>(L, 2), layers);
    lua_createtable(L, 0, 3);
    lua::Userdata::emplace<haylen::lighting3d::LightHarmonics3D>(L, sample.light);
    lua_setfield(L, -2, "light");
    lua_pushnumber(L, sample.share);
    lua_setfield(L, -2, "share");
    lua_pushboolean(L, sample.complete ? 1 : 0);
    lua_setfield(L, -2, "complete");
    return 1;
}

int LightProbeGrid3DBinding::getLightProbeGridCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<RenderWorld3D>(L, 1).getLightProbeGridCount()));
    return 1;
}

int LightProbeGrid3DBinding::setLightProbeGrid(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setLightProbeGrid(component, readOptions(L, 2));
    return 0;
}

int LightProbeGrid3DBinding::refreshLightProbeGrid(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().refreshLightProbeGrid(component);
    return 0;
}

template <auto Field> int LightProbeGrid3DBinding::getField(lua_State* L) {
    const LightProbeGridInstance3D grid = lua::Userdata::check<LightProbeGridInstance3D>(L, 1);
    const RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    lua::Stack::push(L, world.getLightProbeGrid(grid).*Field);
    return 1;
}

// The other fields keep their values, and the new one takes the check of `addLightProbeGrid`.
template <auto Field> int LightProbeGrid3DBinding::setField(lua_State* L) {
    const LightProbeGridInstance3D grid = lua::Userdata::check<LightProbeGridInstance3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    LightProbeGrid3D options = world.getLightProbeGrid(grid);
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    world.setLightProbeGrid(grid, options);
    return 0;
}

// The counts of the probes that light the grid, which are those of its baked probes for a grid that has them.
int LightProbeGrid3DBinding::getCounts(lua_State* L) {
    const LightProbeGridInstance3D grid = lua::Userdata::check<LightProbeGridInstance3D>(L, 1);
    lua::Stack::push(L, LightProbes3D::toVector(RenderWorld3DBinding::pushWorldOf(L, 1).getLightProbeGrid(grid).getCounts()));
    return 1;
}

int LightProbeGrid3DBinding::setCounts(lua_State* L) {
    const LightProbeGridInstance3D grid = lua::Userdata::check<LightProbeGridInstance3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    LightProbeGrid3D options = world.getLightProbeGrid(grid);
    options.counts = LightProbes3D::readCounts(lua::Stack::read<haylen::math::Vec3>(L, 3));
    world.setLightProbeGrid(grid, options);
    return 0;
}

int LightProbeGrid3DBinding::getProbes(lua_State* L) {
    const LightProbeGridInstance3D grid = lua::Userdata::check<LightProbeGridInstance3D>(L, 1);
    const std::optional<LightProbes3D>& probes = RenderWorld3DBinding::pushWorldOf(L, 1).getLightProbeGrid(grid).probes;
    if (!probes) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *probes);
    return 1;
}

// Setting `nil` takes the baked probes away, so the grid captures the world.
int LightProbeGrid3DBinding::setProbes(lua_State* L) {
    const LightProbeGridInstance3D grid = lua::Userdata::check<LightProbeGridInstance3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    LightProbeGrid3D options = world.getLightProbeGrid(grid);
    options.probes = lua_isnil(L, 3) ? std::nullopt : std::optional(lua::Stack::read<LightProbes3D>(L, 3));
    world.setLightProbeGrid(grid, options);
    return 0;
}

int LightProbeGrid3DBinding::refresh(lua_State* L) {
    const LightProbeGridInstance3D grid = lua::Userdata::check<LightProbeGridInstance3D>(L, 1);
    RenderWorld3DBinding::pushWorldOf(L, 1).refreshLightProbeGrid(grid);
    return 0;
}

int LightProbeGrid3DBinding::getValid(lua_State* L) {
    const LightProbeGridInstance3D grid = lua::Userdata::check<LightProbeGridInstance3D>(L, 1);
    lua_pushboolean(L, RenderWorld3DBinding::pushWorldOf(L, 1).containsLightProbeGrid(grid) ? 1 : 0);
    return 1;
}

// Two userdata are the same grid when they hold one handle of one world.
int LightProbeGrid3DBinding::equal(lua_State* L) {
    const LightProbeGridInstance3D* first = lua::Userdata::test<LightProbeGridInstance3D>(L, 1);
    const LightProbeGridInstance3D* second = lua::Userdata::test<LightProbeGridInstance3D>(L, 2);
    if (first == nullptr || second == nullptr || *first != *second) {
        lua_pushboolean(L, 0);
        return 1;
    }

    lua::Userdata::pushField(L, 1, "world");
    lua::Userdata::pushField(L, 2, "world");
    lua_pushboolean(L, lua_rawequal(L, -1, -2));
    return 1;
}

void LightProbeGrid3DBinding::install(lua_State* L) {
    lua::ClassBuilder<LightProbeGridInstance3D>(L).property("position", &lua::Binding::native<&getField<&LightProbeGrid3D::position>>, &lua::Binding::native<&setField<&LightProbeGrid3D::position>>).property("rotation", &lua::Binding::native<&getField<&LightProbeGrid3D::rotation>>, &lua::Binding::native<&setField<&LightProbeGrid3D::rotation>>).property("size", &lua::Binding::native<&getField<&LightProbeGrid3D::size>>, &lua::Binding::native<&setField<&LightProbeGrid3D::size>>).property("counts", &lua::Binding::native<&getCounts>, &lua::Binding::native<&setCounts>).property("blendDistance", &lua::Binding::native<&getField<&LightProbeGrid3D::blendDistance>>, &lua::Binding::native<&setField<&LightProbeGrid3D::blendDistance>>).property("normalBias", &lua::Binding::native<&getField<&LightProbeGrid3D::normalBias>>, &lua::Binding::native<&setField<&LightProbeGrid3D::normalBias>>).property("intensity", &lua::Binding::native<&getField<&LightProbeGrid3D::intensity>>, &lua::Binding::native<&setField<&LightProbeGrid3D::intensity>>).property("priority", &lua::Binding::native<&getField<&LightProbeGrid3D::priority>>, &lua::Binding::native<&setField<&LightProbeGrid3D::priority>>).property("resolution", &lua::Binding::native<&getField<&LightProbeGrid3D::resolution>>, &lua::Binding::native<&setField<&LightProbeGrid3D::resolution>>).property("update", &lua::Binding::native<&getField<&LightProbeGrid3D::update>>, &lua::Binding::native<&setField<&LightProbeGrid3D::update>>).property("updateInterval", &lua::Binding::native<&getField<&LightProbeGrid3D::updateInterval>>, &lua::Binding::native<&setField<&LightProbeGrid3D::updateInterval>>).property("probesPerFrame", &lua::Binding::native<&getField<&LightProbeGrid3D::probesPerFrame>>, &lua::Binding::native<&setField<&LightProbeGrid3D::probesPerFrame>>).property("bounces", &lua::Binding::native<&getField<&LightProbeGrid3D::bounces>>, &lua::Binding::native<&setField<&LightProbeGrid3D::bounces>>).property("levels", &lua::Binding::native<&getField<&LightProbeGrid3D::levels>>, &lua::Binding::native<&setField<&LightProbeGrid3D::levels>>).property("raysPerProbe", &lua::Binding::native<&getField<&LightProbeGrid3D::raysPerProbe>>, &lua::Binding::native<&setField<&LightProbeGrid3D::raysPerProbe>>).property("hysteresis", &lua::Binding::native<&getField<&LightProbeGrid3D::hysteresis>>, &lua::Binding::native<&setField<&LightProbeGrid3D::hysteresis>>).property("layers", &lua::Binding::native<&getField<&LightProbeGrid3D::layers>>, &lua::Binding::native<&setField<&LightProbeGrid3D::layers>>).property("captureLayers", &lua::Binding::native<&getField<&LightProbeGrid3D::captureLayers>>, &lua::Binding::native<&setField<&LightProbeGrid3D::captureLayers>>).property("nearPlane", &lua::Binding::native<&getField<&LightProbeGrid3D::nearPlane>>, &lua::Binding::native<&setField<&LightProbeGrid3D::nearPlane>>).property("farPlane", &lua::Binding::native<&getField<&LightProbeGrid3D::farPlane>>, &lua::Binding::native<&setField<&LightProbeGrid3D::farPlane>>).property("clearColor", &lua::Binding::native<&getField<&LightProbeGrid3D::clearColor>>, &lua::Binding::native<&setField<&LightProbeGrid3D::clearColor>>).property("visible", &lua::Binding::native<&getField<&LightProbeGrid3D::visible>>, &lua::Binding::native<&setField<&LightProbeGrid3D::visible>>).property("probes", &lua::Binding::native<&getProbes>, &lua::Binding::native<&setProbes>).property("valid", &lua::Binding::native<&getValid>).function("refresh", &lua::Binding::native<&refresh>).meta("__eq", &lua::Binding::native<&equal>).install();
}

} // namespace haylen::lua::graphics3d
