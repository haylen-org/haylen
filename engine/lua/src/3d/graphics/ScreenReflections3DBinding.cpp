#include "3d/graphics/ScreenReflections3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::ScreenReflections3D;

int ScreenReflections3DBinding::create(lua_State* L) {
    ScreenReflections3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "distance", options.distance);
        lua::Table::readField(L, 1, "thickness", options.thickness);
        lua::Table::readField(L, 1, "maxRoughness", options.maxRoughness);
        lua::Table::readField(L, 1, "history", options.history);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<ScreenReflections3D>(L, std::make_shared<ScreenReflections3D>(engine.getGraphics(), options));
    return 1;
}

void ScreenReflections3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScreenReflections3D>(L).property("distance", &lua::Binding::native<&ViewEffect3DBinding::getOption<ScreenReflections3D, &ScreenReflections3D::Options::distance>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ScreenReflections3D, &ScreenReflections3D::Options::distance>>).property("thickness", &lua::Binding::native<&ViewEffect3DBinding::getOption<ScreenReflections3D, &ScreenReflections3D::Options::thickness>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ScreenReflections3D, &ScreenReflections3D::Options::thickness>>).property("maxRoughness", &lua::Binding::native<&ViewEffect3DBinding::getOption<ScreenReflections3D, &ScreenReflections3D::Options::maxRoughness>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ScreenReflections3D, &ScreenReflections3D::Options::maxRoughness>>).property("history", &lua::Binding::native<&ViewEffect3DBinding::getOption<ScreenReflections3D, &ScreenReflections3D::Options::history>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ScreenReflections3D, &ScreenReflections3D::Options::history>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<ScreenReflections3D>>).meta("__eq", &lua::Userdata::equal<ScreenReflections3D>).install();
}

} // namespace haylen::lua::graphics3d
