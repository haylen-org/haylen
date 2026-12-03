#include "3d/graphics/LightShafts3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::LightShafts3D;

int LightShafts3DBinding::create(lua_State* L) {
    LightShafts3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "intensity", options.intensity);
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "length", options.length);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<LightShafts3D>(L, std::make_shared<LightShafts3D>(engine.getGraphics(), options));
    return 1;
}

void LightShafts3DBinding::install(lua_State* L) {
    lua::ClassBuilder<LightShafts3D>(L).property("intensity", &lua::Binding::native<&ViewEffect3DBinding::getOption<LightShafts3D, &LightShafts3D::Options::intensity>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<LightShafts3D, &LightShafts3D::Options::intensity>>).property("radius", &lua::Binding::native<&ViewEffect3DBinding::getOption<LightShafts3D, &LightShafts3D::Options::radius>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<LightShafts3D, &LightShafts3D::Options::radius>>).property("length", &lua::Binding::native<&ViewEffect3DBinding::getOption<LightShafts3D, &LightShafts3D::Options::length>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<LightShafts3D, &LightShafts3D::Options::length>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<LightShafts3D>>).meta("__eq", &lua::Userdata::equal<LightShafts3D>).install();
}

} // namespace haylen::lua::graphics3d
