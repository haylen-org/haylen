#include "3d/graphics/ReflectionProbe3DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <type_traits>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/lighting/Environment3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::ReflectionProbeInstance3D;
using haylen::graphics3d::RenderWorld3D;
using haylen::lighting3d::Environment3D;
using haylen::lighting3d::ReflectionProbe3D;

ReflectionProbe3D ReflectionProbe3DBinding::readOptions(lua_State* L, int index) {
    ReflectionProbe3D options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kFields});
    fields.read("position", options.position);
    fields.read("rotation", options.rotation);
    fields.read("size", options.size);
    fields.read("captureOffset", options.captureOffset);
    fields.read("blendDistance", options.blendDistance);
    fields.read("boxProjection", options.boxProjection);
    fields.read("intensity", options.intensity);
    fields.read("priority", options.priority);
    fields.read("resolution", options.resolution);
    fields.read("update", options.update);
    fields.read("updateInterval", options.updateInterval);
    fields.read("facesPerFrame", options.facesPerFrame);
    fields.read("layers", options.layers);
    fields.read("captureLayers", options.captureLayers);
    fields.read("nearPlane", options.nearPlane);
    fields.read("farPlane", options.farPlane);
    fields.read("clearColor", options.clearColor);
    fields.read("turnsEnvironment", options.turnsEnvironment);
    fields.read("visible", options.visible);
    if (fields.push("environment")) {
        options.environment = lua::Stack::read<Environment3D>(L, -1);
        lua_pop(L, 1);
    }

    return options;
}

// Adds a reflection probe with `world:addReflectionProbe([options])`, whose options are the properties of a probe.
int ReflectionProbe3DBinding::addReflectionProbe(lua_State* L) {
    RenderWorld3D& world = lua::Userdata::check<RenderWorld3D>(L, 1);
    const ReflectionProbeInstance3D probe = world.addReflectionProbe(readOptions(L, 2));
    lua::Userdata::emplace<ReflectionProbeInstance3D>(L, probe);
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

int ReflectionProbe3DBinding::removeReflectionProbe(lua_State* L) {
    RenderWorld3D& world = lua::Userdata::check<RenderWorld3D>(L, 1);
    const ReflectionProbeInstance3D probe = lua::Userdata::check<ReflectionProbeInstance3D>(L, 2);
    lua::Userdata::pushField(L, 2, "world");
    if (lua_rawequal(L, -1, 1) == 0) {
        throw std::runtime_error("This reflection probe belongs to another render world.");
    }

    world.removeReflectionProbe(probe);
    return 0;
}

int ReflectionProbe3DBinding::getReflectionProbeCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<RenderWorld3D>(L, 1).getReflectionProbeCount()));
    return 1;
}

int ReflectionProbe3DBinding::setReflectionProbe(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setReflectionProbe(component, readOptions(L, 2));
    return 0;
}

int ReflectionProbe3DBinding::refreshReflectionProbe(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().refreshReflectionProbe(component);
    return 0;
}

template <auto Field> int ReflectionProbe3DBinding::getField(lua_State* L) {
    const ReflectionProbeInstance3D probe = lua::Userdata::check<ReflectionProbeInstance3D>(L, 1);
    const RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    lua::Stack::push(L, world.getReflectionProbe(probe).*Field);
    return 1;
}

// The other fields keep their values, and the new one takes the check of `addReflectionProbe`.
template <auto Field> int ReflectionProbe3DBinding::setField(lua_State* L) {
    const ReflectionProbeInstance3D probe = lua::Userdata::check<ReflectionProbeInstance3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    ReflectionProbe3D options = world.getReflectionProbe(probe);
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    world.setReflectionProbe(probe, options);
    return 0;
}

int ReflectionProbe3DBinding::getEnvironment(lua_State* L) {
    const ReflectionProbeInstance3D probe = lua::Userdata::check<ReflectionProbeInstance3D>(L, 1);
    const std::optional<Environment3D>& environment = RenderWorld3DBinding::pushWorldOf(L, 1).getReflectionProbe(probe).environment;
    if (!environment) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *environment);
    return 1;
}

// Setting `nil` takes the environment away, so the probe captures the world.
int ReflectionProbe3DBinding::setEnvironment(lua_State* L) {
    const ReflectionProbeInstance3D probe = lua::Userdata::check<ReflectionProbeInstance3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    ReflectionProbe3D options = world.getReflectionProbe(probe);
    options.environment = lua_isnil(L, 3) ? std::nullopt : std::optional(lua::Stack::read<Environment3D>(L, 3));
    world.setReflectionProbe(probe, options);
    return 0;
}

int ReflectionProbe3DBinding::refresh(lua_State* L) {
    const ReflectionProbeInstance3D probe = lua::Userdata::check<ReflectionProbeInstance3D>(L, 1);
    RenderWorld3DBinding::pushWorldOf(L, 1).refreshReflectionProbe(probe);
    return 0;
}

int ReflectionProbe3DBinding::getValid(lua_State* L) {
    const ReflectionProbeInstance3D probe = lua::Userdata::check<ReflectionProbeInstance3D>(L, 1);
    lua_pushboolean(L, RenderWorld3DBinding::pushWorldOf(L, 1).containsReflectionProbe(probe) ? 1 : 0);
    return 1;
}

// Two userdata are the same probe when they hold one handle of one world.
int ReflectionProbe3DBinding::equal(lua_State* L) {
    const ReflectionProbeInstance3D* first = lua::Userdata::test<ReflectionProbeInstance3D>(L, 1);
    const ReflectionProbeInstance3D* second = lua::Userdata::test<ReflectionProbeInstance3D>(L, 2);
    if (first == nullptr || second == nullptr || *first != *second) {
        lua_pushboolean(L, 0);
        return 1;
    }

    lua::Userdata::pushField(L, 1, "world");
    lua::Userdata::pushField(L, 2, "world");
    lua_pushboolean(L, lua_rawequal(L, -1, -2));
    return 1;
}

void ReflectionProbe3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ReflectionProbeInstance3D>(L).property("position", &lua::Binding::native<&getField<&ReflectionProbe3D::position>>, &lua::Binding::native<&setField<&ReflectionProbe3D::position>>).property("rotation", &lua::Binding::native<&getField<&ReflectionProbe3D::rotation>>, &lua::Binding::native<&setField<&ReflectionProbe3D::rotation>>).property("size", &lua::Binding::native<&getField<&ReflectionProbe3D::size>>, &lua::Binding::native<&setField<&ReflectionProbe3D::size>>).property("captureOffset", &lua::Binding::native<&getField<&ReflectionProbe3D::captureOffset>>, &lua::Binding::native<&setField<&ReflectionProbe3D::captureOffset>>).property("blendDistance", &lua::Binding::native<&getField<&ReflectionProbe3D::blendDistance>>, &lua::Binding::native<&setField<&ReflectionProbe3D::blendDistance>>).property("boxProjection", &lua::Binding::native<&getField<&ReflectionProbe3D::boxProjection>>, &lua::Binding::native<&setField<&ReflectionProbe3D::boxProjection>>).property("intensity", &lua::Binding::native<&getField<&ReflectionProbe3D::intensity>>, &lua::Binding::native<&setField<&ReflectionProbe3D::intensity>>).property("priority", &lua::Binding::native<&getField<&ReflectionProbe3D::priority>>, &lua::Binding::native<&setField<&ReflectionProbe3D::priority>>).property("resolution", &lua::Binding::native<&getField<&ReflectionProbe3D::resolution>>, &lua::Binding::native<&setField<&ReflectionProbe3D::resolution>>).property("update", &lua::Binding::native<&getField<&ReflectionProbe3D::update>>, &lua::Binding::native<&setField<&ReflectionProbe3D::update>>).property("updateInterval", &lua::Binding::native<&getField<&ReflectionProbe3D::updateInterval>>, &lua::Binding::native<&setField<&ReflectionProbe3D::updateInterval>>).property("facesPerFrame", &lua::Binding::native<&getField<&ReflectionProbe3D::facesPerFrame>>, &lua::Binding::native<&setField<&ReflectionProbe3D::facesPerFrame>>).property("layers", &lua::Binding::native<&getField<&ReflectionProbe3D::layers>>, &lua::Binding::native<&setField<&ReflectionProbe3D::layers>>).property("captureLayers", &lua::Binding::native<&getField<&ReflectionProbe3D::captureLayers>>, &lua::Binding::native<&setField<&ReflectionProbe3D::captureLayers>>).property("nearPlane", &lua::Binding::native<&getField<&ReflectionProbe3D::nearPlane>>, &lua::Binding::native<&setField<&ReflectionProbe3D::nearPlane>>).property("farPlane", &lua::Binding::native<&getField<&ReflectionProbe3D::farPlane>>, &lua::Binding::native<&setField<&ReflectionProbe3D::farPlane>>).property("clearColor", &lua::Binding::native<&getField<&ReflectionProbe3D::clearColor>>, &lua::Binding::native<&setField<&ReflectionProbe3D::clearColor>>).property("visible", &lua::Binding::native<&getField<&ReflectionProbe3D::visible>>, &lua::Binding::native<&setField<&ReflectionProbe3D::visible>>).property("environment", &lua::Binding::native<&getEnvironment>, &lua::Binding::native<&setEnvironment>).property("turnsEnvironment", &lua::Binding::native<&getField<&ReflectionProbe3D::turnsEnvironment>>, &lua::Binding::native<&setField<&ReflectionProbe3D::turnsEnvironment>>).property("valid", &lua::Binding::native<&getValid>).function("refresh", &lua::Binding::native<&refresh>).meta("__eq", &lua::Binding::native<&equal>).install();
}

} // namespace haylen::lua::graphics3d
