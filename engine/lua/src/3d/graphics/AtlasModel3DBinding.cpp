#include "3d/graphics/AtlasModel3DBinding.hpp"

#include <lua.hpp>

#include <string_view>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::AtlasModel3D;

void AtlasModel3DBinding::install(lua_State* L) {
    lua::ClassBuilder<AtlasModel3D> builder(L);
    builder.property("node", &lua::Binding::native<&getNode>);
    builder.property("removed", &lua::Binding::native<&isRemoved>);
    builder.property("sprite", &lua::Binding::native<&getSprite>);
    builder.property("texture", &lua::Binding::native<&getTexture>);
    builder.function("remove", &lua::Binding::native<&remove>);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<AtlasModel3D>>);
    builder.install();
}

void AtlasModel3DBinding::push(lua_State* L, const AtlasModel3D& model) {
    lua::Userdata::emplace<AtlasModel3D>(L, model);
}

int AtlasModel3DBinding::getNode(lua_State* L) {
    lua::nodes::NodeBinding::pushNode(L, lua::Userdata::check<AtlasModel3D>(L, 1).getNode());
    return 1;
}

int AtlasModel3DBinding::getTexture(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<AtlasModel3D>(L, 1).getTexture());
    return 1;
}

int AtlasModel3DBinding::getSprite(lua_State* L) {
    const AtlasModel3D::Sprite sprite = lua::Userdata::check<AtlasModel3D>(L, 1).getSprite();
    lua::Userdata::pushField(L, 1, "sprite");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_createtable(L, 0, 6);
        lua::Userdata::setField(L, 1, "sprite", lua_gettop(L));
    }

    const int table = lua_gettop(L);
    lua_getfield(L, table, "source");
    if (auto* source = lua::Userdata::test<haylen::math::Rect2D>(L, -1); source != nullptr) {
        *source = sprite.source;
    } else {
        lua::Stack::push(L, sprite.source);
        lua_setfield(L, table, "source");
    }

    lua_settop(L, table);
    lua::Stack::push(L, sprite.width);
    lua_setfield(L, -2, "width");
    lua::Stack::push(L, sprite.height);
    lua_setfield(L, -2, "height");
    lua::Stack::push(L, sprite.pivotX);
    lua_setfield(L, -2, "pivotX");
    lua::Stack::push(L, sprite.pivotY);
    lua_setfield(L, -2, "pivotY");
    lua::Stack::push(L, std::string_view("premultiplied"));
    lua_setfield(L, -2, "blend");
    return 1;
}

int AtlasModel3DBinding::remove(lua_State* L) {
    lua::Userdata::check<AtlasModel3D>(L, 1).remove();
    return 0;
}

int AtlasModel3DBinding::isRemoved(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<AtlasModel3D>(L, 1).isRemoved());
    return 1;
}

} // namespace haylen::lua::graphics3d
