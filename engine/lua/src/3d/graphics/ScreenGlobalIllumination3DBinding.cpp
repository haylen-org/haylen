#include "3d/graphics/ScreenGlobalIllumination3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::ScreenGlobalIllumination3D;

int ScreenGlobalIllumination3DBinding::create(lua_State* L) {
    ScreenGlobalIllumination3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "distance", options.distance);
        lua::Table::readField(L, 1, "thickness", options.thickness);
        lua::Table::readField(L, 1, "history", options.history);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<ScreenGlobalIllumination3D>(L, std::make_shared<ScreenGlobalIllumination3D>(engine.getGraphics(), options));
    return 1;
}

void ScreenGlobalIllumination3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScreenGlobalIllumination3D>(L).property("distance", &lua::Binding::native<&ViewEffect3DBinding::getOption<ScreenGlobalIllumination3D, &ScreenGlobalIllumination3D::Options::distance>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ScreenGlobalIllumination3D, &ScreenGlobalIllumination3D::Options::distance>>).property("thickness", &lua::Binding::native<&ViewEffect3DBinding::getOption<ScreenGlobalIllumination3D, &ScreenGlobalIllumination3D::Options::thickness>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ScreenGlobalIllumination3D, &ScreenGlobalIllumination3D::Options::thickness>>).property("history", &lua::Binding::native<&ViewEffect3DBinding::getOption<ScreenGlobalIllumination3D, &ScreenGlobalIllumination3D::Options::history>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ScreenGlobalIllumination3D, &ScreenGlobalIllumination3D::Options::history>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<ScreenGlobalIllumination3D>>).meta("__eq", &lua::Userdata::equal<ScreenGlobalIllumination3D>).install();
}

} // namespace haylen::lua::graphics3d
