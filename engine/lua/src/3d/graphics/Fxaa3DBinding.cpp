#include "3d/graphics/Fxaa3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Fxaa3D;

int Fxaa3DBinding::create(lua_State* L) {
    Fxaa3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "edgeThreshold", options.edgeThreshold);
        lua::Table::readField(L, 1, "edgeThresholdMin", options.edgeThresholdMin);
        lua::Table::readField(L, 1, "subpixel", options.subpixel);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<Fxaa3D>(L, std::make_shared<Fxaa3D>(engine.getGraphics(), options));
    return 1;
}

void Fxaa3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Fxaa3D>(L).property("edgeThreshold", &lua::Binding::native<&ViewEffect3DBinding::getOption<Fxaa3D, &Fxaa3D::Options::edgeThreshold>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Fxaa3D, &Fxaa3D::Options::edgeThreshold>>).property("edgeThresholdMin", &lua::Binding::native<&ViewEffect3DBinding::getOption<Fxaa3D, &Fxaa3D::Options::edgeThresholdMin>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Fxaa3D, &Fxaa3D::Options::edgeThresholdMin>>).property("subpixel", &lua::Binding::native<&ViewEffect3DBinding::getOption<Fxaa3D, &Fxaa3D::Options::subpixel>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Fxaa3D, &Fxaa3D::Options::subpixel>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<Fxaa3D>>).meta("__eq", &lua::Userdata::equal<Fxaa3D>).install();
}

} // namespace haylen::lua::graphics3d
