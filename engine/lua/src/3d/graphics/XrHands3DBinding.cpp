#include "3d/graphics/XrHands3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "xr/SessionBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::XrHands3D;

int XrHands3DBinding::create(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    XrHands3D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kFields});
        fields.read("joints", options.joints);
        fields.read("bones", options.bones);
        fields.read("layers", options.layers);
        fields.read("color", options.color);
        fields.read("activeColor", options.activeColor);
    }

    lua::Userdata::emplace<XrHands3D>(L, std::make_shared<XrHands3D>(lua::Runtime::getEngine(L).getGraphics(), world, options));
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

int XrHands3DBinding::update(lua_State* L) {
    XrHands3D& hands = lua::Userdata::check<XrHands3D>(L, 1);
    const haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 2);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 3);
    hands.update(session, camera);
    return 0;
}

int XrHands3DBinding::joints(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<XrHands3D>(L, 1).getOptions().joints);
    return 1;
}

int XrHands3DBinding::setJoints(lua_State* L) {
    XrHands3D& hands = lua::Userdata::check<XrHands3D>(L, 1);
    XrHands3D::Options options = hands.getOptions();
    options.joints = lua::Stack::read<bool>(L, 2);
    hands.setOptions(options);
    return 0;
}

int XrHands3DBinding::bones(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<XrHands3D>(L, 1).getOptions().bones);
    return 1;
}

int XrHands3DBinding::setBones(lua_State* L) {
    XrHands3D& hands = lua::Userdata::check<XrHands3D>(L, 1);
    XrHands3D::Options options = hands.getOptions();
    options.bones = lua::Stack::read<bool>(L, 2);
    hands.setOptions(options);
    return 0;
}

void XrHands3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<XrHands3D>(L)
        .function("update", &lua::Binding::native<&update>)
        .property("joints", &lua::Binding::native<&joints>, &lua::Binding::native<&setJoints>)
        .property("bones", &lua::Binding::native<&bones>, &lua::Binding::native<&setBones>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<XrHands3D>>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
