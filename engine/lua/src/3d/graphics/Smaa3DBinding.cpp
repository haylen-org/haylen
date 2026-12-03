#include "3d/graphics/Smaa3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Smaa3D;

int Smaa3DBinding::create(lua_State* L) {
    Smaa3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "threshold", options.threshold);
        lua::Table::readField(L, 1, "localContrast", options.localContrast);
        lua::Table::readField(L, 1, "searchSteps", options.searchSteps);
        lua::Table::readField(L, 1, "cornerRounding", options.cornerRounding);
        lua::Table::readField(L, 1, "diagonalSteps", options.diagonalSteps);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<Smaa3D>(L, std::make_shared<Smaa3D>(engine.getGraphics(), options));
    return 1;
}

void Smaa3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Smaa3D>(L).property("threshold", &lua::Binding::native<&ViewEffect3DBinding::getOption<Smaa3D, &Smaa3D::Options::threshold>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Smaa3D, &Smaa3D::Options::threshold>>).property("localContrast", &lua::Binding::native<&ViewEffect3DBinding::getOption<Smaa3D, &Smaa3D::Options::localContrast>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Smaa3D, &Smaa3D::Options::localContrast>>).property("searchSteps", &lua::Binding::native<&ViewEffect3DBinding::getOption<Smaa3D, &Smaa3D::Options::searchSteps>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Smaa3D, &Smaa3D::Options::searchSteps>>).property("cornerRounding", &lua::Binding::native<&ViewEffect3DBinding::getOption<Smaa3D, &Smaa3D::Options::cornerRounding>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Smaa3D, &Smaa3D::Options::cornerRounding>>).property("diagonalSteps", &lua::Binding::native<&ViewEffect3DBinding::getOption<Smaa3D, &Smaa3D::Options::diagonalSteps>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Smaa3D, &Smaa3D::Options::diagonalSteps>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<Smaa3D>>).meta("__eq", &lua::Userdata::equal<Smaa3D>).install();
}

} // namespace haylen::lua::graphics3d
