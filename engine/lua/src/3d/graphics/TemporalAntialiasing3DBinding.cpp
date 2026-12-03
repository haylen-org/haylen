#include "3d/graphics/TemporalAntialiasing3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::TemporalAntialiasing3D;

int TemporalAntialiasing3DBinding::create(lua_State* L) {
    TemporalAntialiasing3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "feedback", options.feedback);
        lua::Table::readField(L, 1, "varianceClip", options.varianceClip);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<TemporalAntialiasing3D>(L, std::make_shared<TemporalAntialiasing3D>(engine.getGraphics(), options));
    return 1;
}

void TemporalAntialiasing3DBinding::install(lua_State* L) {
    lua::ClassBuilder<TemporalAntialiasing3D>(L).property("feedback", &lua::Binding::native<&ViewEffect3DBinding::getOption<TemporalAntialiasing3D, &TemporalAntialiasing3D::Options::feedback>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<TemporalAntialiasing3D, &TemporalAntialiasing3D::Options::feedback>>).property("varianceClip", &lua::Binding::native<&ViewEffect3DBinding::getOption<TemporalAntialiasing3D, &TemporalAntialiasing3D::Options::varianceClip>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<TemporalAntialiasing3D, &TemporalAntialiasing3D::Options::varianceClip>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<TemporalAntialiasing3D>>).meta("__eq", &lua::Userdata::equal<TemporalAntialiasing3D>).install();
}

} // namespace haylen::lua::graphics3d
