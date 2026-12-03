#include "3d/graphics/ContactShadows3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::ContactShadows3D;

int ContactShadows3DBinding::create(lua_State* L) {
    ContactShadows3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "length", options.length);
        lua::Table::readField(L, 1, "thickness", options.thickness);
        lua::Table::readField(L, 1, "history", options.history);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<ContactShadows3D>(L, std::make_shared<ContactShadows3D>(engine.getGraphics(), options));
    return 1;
}

void ContactShadows3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ContactShadows3D>(L).property("length", &lua::Binding::native<&ViewEffect3DBinding::getOption<ContactShadows3D, &ContactShadows3D::Options::length>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ContactShadows3D, &ContactShadows3D::Options::length>>).property("thickness", &lua::Binding::native<&ViewEffect3DBinding::getOption<ContactShadows3D, &ContactShadows3D::Options::thickness>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ContactShadows3D, &ContactShadows3D::Options::thickness>>).property("history", &lua::Binding::native<&ViewEffect3DBinding::getOption<ContactShadows3D, &ContactShadows3D::Options::history>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<ContactShadows3D, &ContactShadows3D::Options::history>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<ContactShadows3D>>).meta("__eq", &lua::Userdata::equal<ContactShadows3D>).install();
}

} // namespace haylen::lua::graphics3d
