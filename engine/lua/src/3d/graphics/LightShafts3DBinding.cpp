#include "3d/graphics/LightShafts3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/3d/PostEffects3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::LightShafts3D;

LightShafts3D::Options LightShafts3DBinding::readOptions(lua_State* L, int index) {
    LightShafts3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    lua::Table::checkFields(L, index, {kFields});
    lua::Table::readField(L, index, "intensity", options.intensity);
    lua::Table::readField(L, index, "radius", options.radius);
    lua::Table::readField(L, index, "length", options.length);
    return options;
}

void LightShafts3DBinding::pushOptions(lua_State* L, const LightShafts3D::Options& options) {
    lua_createtable(L, 0, static_cast<int>(kFields.size()));
    lua::Stack::push(L, options.intensity);
    lua_setfield(L, -2, "intensity");
    lua::Stack::push(L, options.radius);
    lua_setfield(L, -2, "radius");
    lua::Stack::push(L, options.length);
    lua_setfield(L, -2, "length");
}

int LightShafts3DBinding::create(lua_State* L) {
    const LightShafts3D::Options options = readOptions(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<LightShafts3D>(L, std::make_shared<LightShafts3D>(engine.getGraphics(), options));
    return 1;
}

void LightShafts3DBinding::install(lua_State* L) {
    lua::PostEffects3D::add<LightShafts3D, LightShafts3D::Options, &readOptions, &pushOptions>(L);
    lua::ClassBuilder<LightShafts3D>(L).property("intensity", &lua::Binding::native<&ViewEffect3DBinding::getOption<LightShafts3D, &LightShafts3D::Options::intensity>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<LightShafts3D, &LightShafts3D::Options::intensity>>).property("radius", &lua::Binding::native<&ViewEffect3DBinding::getOption<LightShafts3D, &LightShafts3D::Options::radius>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<LightShafts3D, &LightShafts3D::Options::radius>>).property("length", &lua::Binding::native<&ViewEffect3DBinding::getOption<LightShafts3D, &LightShafts3D::Options::length>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<LightShafts3D, &LightShafts3D::Options::length>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<LightShafts3D>>).meta("__eq", &lua::Userdata::equal<LightShafts3D>).install();
}

} // namespace haylen::lua::graphics3d
