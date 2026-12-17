#include "3d/graphics/Bloom3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/3d/PostEffects3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Bloom3D;

Bloom3D::Options Bloom3DBinding::readOptions(lua_State* L, int index) {
    Bloom3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    lua::Table::checkFields(L, index, {kFields});
    lua::Table::readField(L, index, "intensity", options.intensity);
    lua::Table::readField(L, index, "threshold", options.threshold);
    lua::Table::readField(L, index, "knee", options.knee);
    lua::Table::readField(L, index, "radius", options.radius);
    lua::Table::readField(L, index, "levels", options.levels);
    lua_getfield(L, index, "dirt");
    if (!lua_isnil(L, -1)) {
        options.dirt = lua::Stack::read<haylen::graphics::Texture>(L, -1);
    }
    lua_pop(L, 1);
    lua::Table::readField(L, index, "dirtIntensity", options.dirtIntensity);
    return options;
}

void Bloom3DBinding::pushOptions(lua_State* L, const Bloom3D::Options& options) {
    lua_createtable(L, 0, static_cast<int>(kFields.size()));
    lua::Stack::push(L, options.intensity);
    lua_setfield(L, -2, "intensity");
    lua::Stack::push(L, options.threshold);
    lua_setfield(L, -2, "threshold");
    lua::Stack::push(L, options.knee);
    lua_setfield(L, -2, "knee");
    lua::Stack::push(L, options.radius);
    lua_setfield(L, -2, "radius");
    lua::Stack::push(L, options.levels);
    lua_setfield(L, -2, "levels");
    if (options.dirt.isValid()) {
        lua::Stack::push(L, options.dirt);
        lua_setfield(L, -2, "dirt");
    }

    lua::Stack::push(L, options.dirtIntensity);
    lua_setfield(L, -2, "dirtIntensity");
}

int Bloom3DBinding::create(lua_State* L) {
    const Bloom3D::Options options = readOptions(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<Bloom3D>(L, std::make_shared<Bloom3D>(engine.getGraphics(), options));
    return 1;
}

int Bloom3DBinding::getDirt(lua_State* L) {
    const haylen::graphics::Texture& dirt = lua::Userdata::check<Bloom3D>(L, 1).getOptions().dirt;
    if (!dirt.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, dirt);
    return 1;
}

int Bloom3DBinding::setDirt(lua_State* L) {
    Bloom3D& bloom = lua::Userdata::check<Bloom3D>(L, 1);
    Bloom3D::Options options = bloom.getOptions();
    options.dirt = lua_isnil(L, 3) ? haylen::graphics::Texture() : lua::Stack::read<haylen::graphics::Texture>(L, 3);
    bloom.setOptions(options);
    return 0;
}

void Bloom3DBinding::install(lua_State* L) {
    lua::PostEffects3D::add<Bloom3D, Bloom3D::Options, &readOptions, &pushOptions>(L);
    lua::ClassBuilder<Bloom3D>(L).property("intensity", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::intensity>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::intensity>>).property("threshold", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::threshold>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::threshold>>).property("knee", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::knee>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::knee>>).property("radius", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::radius>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::radius>>).property("levels", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::levels>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::levels>>).property("dirt", &lua::Binding::native<&getDirt>, &lua::Binding::native<&setDirt>).property("dirtIntensity", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::dirtIntensity>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::dirtIntensity>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<Bloom3D>>).meta("__eq", &lua::Userdata::equal<Bloom3D>).install();
}

} // namespace haylen::lua::graphics3d
