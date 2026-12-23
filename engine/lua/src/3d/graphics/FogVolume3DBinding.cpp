#include "3d/graphics/FogVolume3DBinding.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <type_traits>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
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

using haylen::graphics3d::FogVolumeInstance3D;
using haylen::graphics3d::RenderWorld3D;
using haylen::lighting3d::FogVolume3D;

FogVolume3D FogVolume3DBinding::readOptions(lua_State* L, int index) {
    FogVolume3D options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kFields});
    fields.read("shape", options.shape);
    fields.read("position", options.position);
    fields.read("rotation", options.rotation);
    fields.read("size", options.size);
    fields.read("density", options.density);
    fields.read("fadeDistance", options.fadeDistance);
    fields.read("color", options.color);
    fields.read("intensity", options.intensity);
    fields.read("environment", options.environment);
    fields.read("scattering", options.scattering);
    fields.read("tint", options.tint);
    fields.read("anisotropy", options.anisotropy);
    fields.read("noise", options.noise);
    fields.read("noiseSize", options.noiseSize);
    fields.read("noiseVelocity", options.noiseVelocity);
    fields.read("layers", options.layers);
    fields.read("visible", options.visible);
    return options;
}

// Adds a volume of fog with `world:addFogVolume([options])`, whose options are the properties of a volume.
int FogVolume3DBinding::addFogVolume(lua_State* L) {
    RenderWorld3D& world = lua::Userdata::check<RenderWorld3D>(L, 1);
    const FogVolumeInstance3D volume = world.addFogVolume(readOptions(L, 2));
    lua::Userdata::emplace<FogVolumeInstance3D>(L, volume);
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

int FogVolume3DBinding::removeFogVolume(lua_State* L) {
    RenderWorld3D& world = lua::Userdata::check<RenderWorld3D>(L, 1);
    const FogVolumeInstance3D volume = lua::Userdata::check<FogVolumeInstance3D>(L, 2);
    lua::Userdata::pushField(L, 2, "world");
    if (lua_rawequal(L, -1, 1) == 0) {
        throw std::runtime_error("This volume of fog belongs to another render world.");
    }

    world.removeFogVolume(volume);
    return 0;
}

int FogVolume3DBinding::getFogVolumeCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<RenderWorld3D>(L, 1).getFogVolumeCount()));
    return 1;
}

int FogVolume3DBinding::setFogVolume(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setFogVolume(component, readOptions(L, 2));
    return 0;
}

template <auto Field> int FogVolume3DBinding::getField(lua_State* L) {
    const FogVolumeInstance3D volume = lua::Userdata::check<FogVolumeInstance3D>(L, 1);
    const RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    lua::Stack::push(L, world.getFogVolume(volume).*Field);
    return 1;
}

// The other fields keep their values, and the new one takes the check of `addFogVolume`.
template <auto Field> int FogVolume3DBinding::setField(lua_State* L) {
    const FogVolumeInstance3D volume = lua::Userdata::check<FogVolumeInstance3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    FogVolume3D options = world.getFogVolume(volume);
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    world.setFogVolume(volume, options);
    return 0;
}

int FogVolume3DBinding::getValid(lua_State* L) {
    const FogVolumeInstance3D volume = lua::Userdata::check<FogVolumeInstance3D>(L, 1);
    lua_pushboolean(L, RenderWorld3DBinding::pushWorldOf(L, 1).containsFogVolume(volume) ? 1 : 0);
    return 1;
}

// Two userdata are the same volume when they hold one handle of one world.
int FogVolume3DBinding::equal(lua_State* L) {
    const FogVolumeInstance3D* first = lua::Userdata::test<FogVolumeInstance3D>(L, 1);
    const FogVolumeInstance3D* second = lua::Userdata::test<FogVolumeInstance3D>(L, 2);
    if (first == nullptr || second == nullptr || *first != *second) {
        lua_pushboolean(L, 0);
        return 1;
    }

    lua::Userdata::pushField(L, 1, "world");
    lua::Userdata::pushField(L, 2, "world");
    lua_pushboolean(L, lua_rawequal(L, -1, -2));
    return 1;
}

void FogVolume3DBinding::install(lua_State* L) {
    lua::ClassBuilder<FogVolumeInstance3D>(L).property("shape", &lua::Binding::native<&getField<&FogVolume3D::shape>>, &lua::Binding::native<&setField<&FogVolume3D::shape>>).property("position", &lua::Binding::native<&getField<&FogVolume3D::position>>, &lua::Binding::native<&setField<&FogVolume3D::position>>).property("rotation", &lua::Binding::native<&getField<&FogVolume3D::rotation>>, &lua::Binding::native<&setField<&FogVolume3D::rotation>>).property("size", &lua::Binding::native<&getField<&FogVolume3D::size>>, &lua::Binding::native<&setField<&FogVolume3D::size>>).property("density", &lua::Binding::native<&getField<&FogVolume3D::density>>, &lua::Binding::native<&setField<&FogVolume3D::density>>).property("fadeDistance", &lua::Binding::native<&getField<&FogVolume3D::fadeDistance>>, &lua::Binding::native<&setField<&FogVolume3D::fadeDistance>>).property("color", &lua::Binding::native<&getField<&FogVolume3D::color>>, &lua::Binding::native<&setField<&FogVolume3D::color>>).property("intensity", &lua::Binding::native<&getField<&FogVolume3D::intensity>>, &lua::Binding::native<&setField<&FogVolume3D::intensity>>).property("environment", &lua::Binding::native<&getField<&FogVolume3D::environment>>, &lua::Binding::native<&setField<&FogVolume3D::environment>>).property("scattering", &lua::Binding::native<&getField<&FogVolume3D::scattering>>, &lua::Binding::native<&setField<&FogVolume3D::scattering>>).property("tint", &lua::Binding::native<&getField<&FogVolume3D::tint>>, &lua::Binding::native<&setField<&FogVolume3D::tint>>).property("anisotropy", &lua::Binding::native<&getField<&FogVolume3D::anisotropy>>, &lua::Binding::native<&setField<&FogVolume3D::anisotropy>>).property("noise", &lua::Binding::native<&getField<&FogVolume3D::noise>>, &lua::Binding::native<&setField<&FogVolume3D::noise>>).property("noiseSize", &lua::Binding::native<&getField<&FogVolume3D::noiseSize>>, &lua::Binding::native<&setField<&FogVolume3D::noiseSize>>).property("noiseVelocity", &lua::Binding::native<&getField<&FogVolume3D::noiseVelocity>>, &lua::Binding::native<&setField<&FogVolume3D::noiseVelocity>>).property("layers", &lua::Binding::native<&getField<&FogVolume3D::layers>>, &lua::Binding::native<&setField<&FogVolume3D::layers>>).property("visible", &lua::Binding::native<&getField<&FogVolume3D::visible>>, &lua::Binding::native<&setField<&FogVolume3D::visible>>).property("valid", &lua::Binding::native<&getValid>).meta("__eq", &lua::Binding::native<&equal>).install();
}

} // namespace haylen::lua::graphics3d
