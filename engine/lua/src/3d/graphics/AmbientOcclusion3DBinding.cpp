#include "3d/graphics/AmbientOcclusion3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::AmbientOcclusion3D;

int AmbientOcclusion3DBinding::create(lua_State* L) {
    AmbientOcclusion3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "intensity", options.intensity);
        lua::Table::readField(L, 1, "bias", options.bias);
        lua::Table::readField(L, 1, "method", options.method);
        lua::Table::readField(L, 1, "history", options.history);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<AmbientOcclusion3D>(L, std::make_shared<AmbientOcclusion3D>(engine.getGraphics(), options));
    return 1;
}

void AmbientOcclusion3DBinding::install(lua_State* L) {
    lua::ClassBuilder<AmbientOcclusion3D>(L).property("radius", &lua::Binding::native<&ViewEffect3DBinding::getOption<AmbientOcclusion3D, &AmbientOcclusion3D::Options::radius>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<AmbientOcclusion3D, &AmbientOcclusion3D::Options::radius>>).property("intensity", &lua::Binding::native<&ViewEffect3DBinding::getOption<AmbientOcclusion3D, &AmbientOcclusion3D::Options::intensity>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<AmbientOcclusion3D, &AmbientOcclusion3D::Options::intensity>>).property("bias", &lua::Binding::native<&ViewEffect3DBinding::getOption<AmbientOcclusion3D, &AmbientOcclusion3D::Options::bias>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<AmbientOcclusion3D, &AmbientOcclusion3D::Options::bias>>).property("method", &lua::Binding::native<&ViewEffect3DBinding::getOption<AmbientOcclusion3D, &AmbientOcclusion3D::Options::method>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<AmbientOcclusion3D, &AmbientOcclusion3D::Options::method>>).property("history", &lua::Binding::native<&ViewEffect3DBinding::getOption<AmbientOcclusion3D, &AmbientOcclusion3D::Options::history>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<AmbientOcclusion3D, &AmbientOcclusion3D::Options::history>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<AmbientOcclusion3D>>).meta("__eq", &lua::Userdata::equal<AmbientOcclusion3D>).install();
}

} // namespace haylen::lua::graphics3d
