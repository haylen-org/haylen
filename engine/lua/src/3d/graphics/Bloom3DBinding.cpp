#include "3d/graphics/Bloom3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Bloom3D;

int Bloom3DBinding::create(lua_State* L) {
    Bloom3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "intensity", options.intensity);
        lua::Table::readField(L, 1, "threshold", options.threshold);
        lua::Table::readField(L, 1, "knee", options.knee);
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "levels", options.levels);
        lua_getfield(L, 1, "dirt");
        if (!lua_isnil(L, -1)) {
            options.dirt = lua::Stack::read<haylen::graphics::Texture>(L, -1);
        }
        lua_pop(L, 1);
        lua::Table::readField(L, 1, "dirtIntensity", options.dirtIntensity);
    }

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
    lua::ClassBuilder<Bloom3D>(L).property("intensity", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::intensity>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::intensity>>).property("threshold", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::threshold>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::threshold>>).property("knee", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::knee>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::knee>>).property("radius", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::radius>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::radius>>).property("levels", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::levels>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::levels>>).property("dirt", &lua::Binding::native<&getDirt>, &lua::Binding::native<&setDirt>).property("dirtIntensity", &lua::Binding::native<&ViewEffect3DBinding::getOption<Bloom3D, &Bloom3D::Options::dirtIntensity>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Bloom3D, &Bloom3D::Options::dirtIntensity>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<Bloom3D>>).meta("__eq", &lua::Userdata::equal<Bloom3D>).install();
}

} // namespace haylen::lua::graphics3d
