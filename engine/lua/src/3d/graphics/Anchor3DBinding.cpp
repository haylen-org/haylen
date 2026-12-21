#include "3d/graphics/Anchor3DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>
#include <variant>

#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/GuiAnchorConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Anchor3D;

// A mesh instance follows its world, which its userdata keeps under `world`.
Anchor3D::Target Anchor3DBinding::readTarget(lua_State* L, int index) {
    if (const haylen::nodes3d::Node3D* node = lua::Userdata::test<haylen::nodes3d::Node3D>(L, index)) {
        return *node;
    }

    if (const haylen::graphics3d::MeshInstance3D* instance = lua::Userdata::test<haylen::graphics3d::MeshInstance3D>(L, index)) {
        lua::Userdata::pushField(L, index, "world");
        const std::shared_ptr<haylen::graphics3d::RenderWorld3D> world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, -1);
        lua_pop(L, 1);
        return Anchor3D::InstanceTarget{.world = world, .instance = *instance};
    }

    if (!lua::Converter<haylen::math::Vec3>::is(L, index)) {
        luaL_typeerror(L, index, "Vec3, Node3D or MeshInstance3D");
    }

    return lua::Stack::read<haylen::math::Vec3>(L, index);
}

std::optional<Anchor3D::LeaderStyle> Anchor3DBinding::readLeader(lua_State* L, int index) {
    if (lua_isnoneornil(L, index) || (lua_isboolean(L, index) && lua_toboolean(L, index) == 0)) {
        return std::nullopt;
    }

    Anchor3D::LeaderStyle leader;
    if (lua_isboolean(L, index)) {
        return leader;
    }

    lua::Table::requireType(L, "leader", LUA_TTABLE);
    lua::Table::checkFields(L, index, {kLeaderFields});
    lua::Table::readField(L, index, "color", leader.color);
    lua::Table::readField(L, index, "width", leader.width);
    return leader;
}

int Anchor3DBinding::create(lua_State* L) {
    haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 1);
    Anchor3D::Target target = readTarget(L, 2);
    Anchor3D::Options options;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {kFields});
        lua::Table::readField(L, 3, "offset", options.offset);
        lua_getfield(L, 3, "leader");
        options.leader = readLeader(L, lua_gettop(L));
        lua_pop(L, 1);
        lua::Table::readField(L, 3, "occlusion", options.occlusion);
        lua::Table::readField(L, 3, "clampToScreen", options.clampToScreen);
        lua::Table::readField(L, 3, "arrow", options.arrow);
        lua::Table::readField(L, 3, "pivot", options.pivot);
        lua::Table::readField(L, 3, "scaleDistance", options.scaleDistance);
        lua::Table::readField(L, 3, "minScale", options.minScale);
        lua::Table::readField(L, 3, "maxScale", options.maxScale);
        lua::Table::readField(L, 3, "fadeTime", options.fadeTime);
        lua::Table::readField(L, 3, "occlusionRadius", options.occlusionRadius);
    }

    const std::shared_ptr<Anchor3D> anchor = std::make_shared<Anchor3D>(camera, std::move(target), options);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getRenderer().addAnchor(anchor);
    lua::Userdata::emplace<Anchor3D>(L, anchor);
    const int created = lua_gettop(L);
    lua::Userdata::setField(L, created, "camera", 1);
    lua::Userdata::setField(L, created, "target", 2);
    return 1;
}

int Anchor3DBinding::getCamera(lua_State* L) {
    static_cast<void>(lua::Userdata::check<Anchor3D>(L, 1));
    lua::Userdata::pushField(L, 1, "camera");
    return 1;
}

// A point reads as the point the anchor holds, and a node or a mesh instance as the value that set it.
int Anchor3DBinding::getTarget(lua_State* L) {
    const Anchor3D& anchor = lua::Userdata::check<Anchor3D>(L, 1);
    if (const haylen::math::Vec3* point = std::get_if<haylen::math::Vec3>(&anchor.getTarget())) {
        lua::Stack::push(L, *point);
        return 1;
    }

    lua::Userdata::pushField(L, 1, "target");
    return 1;
}

int Anchor3DBinding::setTarget(lua_State* L) {
    Anchor3D& anchor = lua::Userdata::check<Anchor3D>(L, 1);
    anchor.setTarget(readTarget(L, 3));
    lua::Userdata::setField(L, 1, "target", 3);
    return 0;
}

int Anchor3DBinding::getVisibility(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Anchor3D>(L, 1).getVisibility());
    return 1;
}

int Anchor3DBinding::getLeader(lua_State* L) {
    const std::optional<Anchor3D::LeaderStyle>& leader = lua::Userdata::check<Anchor3D>(L, 1).getOptions().leader;
    if (!leader) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    lua::Stack::push(L, leader->color);
    lua_setfield(L, -2, "color");
    lua_pushnumber(L, leader->width);
    lua_setfield(L, -2, "width");
    return 1;
}

int Anchor3DBinding::setLeader(lua_State* L) {
    Anchor3D& anchor = lua::Userdata::check<Anchor3D>(L, 1);
    Anchor3D::Options options = anchor.getOptions();
    options.leader = readLeader(L, 3);
    anchor.setOptions(options);
    return 0;
}

void Anchor3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<Anchor3D>(L)
        .property("camera", &lua::Binding::native<&getCamera>)
        .property("target", &lua::Binding::native<&getTarget>, &lua::Binding::native<&setTarget>)
        .property("offset", &lua::Binding::native<&ViewEffect3DBinding::getOption<Anchor3D, &Anchor3D::Options::offset>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Anchor3D, &Anchor3D::Options::offset>>)
        .property("leader", &lua::Binding::native<&getLeader>, &lua::Binding::native<&setLeader>)
        .property("occlusion", &lua::Binding::native<&ViewEffect3DBinding::getOption<Anchor3D, &Anchor3D::Options::occlusion>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Anchor3D, &Anchor3D::Options::occlusion>>)
        .property("clampToScreen", &lua::Binding::native<&ViewEffect3DBinding::getOption<Anchor3D, &Anchor3D::Options::clampToScreen>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Anchor3D, &Anchor3D::Options::clampToScreen>>)
        .property("arrow", &lua::Binding::native<&ViewEffect3DBinding::getOption<Anchor3D, &Anchor3D::Options::arrow>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Anchor3D, &Anchor3D::Options::arrow>>)
        .property("pivot", &lua::Binding::native<&ViewEffect3DBinding::getOption<Anchor3D, &Anchor3D::Options::pivot>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Anchor3D, &Anchor3D::Options::pivot>>)
        .property("scaleDistance", &lua::Binding::native<&ViewEffect3DBinding::getOption<Anchor3D, &Anchor3D::Options::scaleDistance>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Anchor3D, &Anchor3D::Options::scaleDistance>>)
        .property("minScale", &lua::Binding::native<&ViewEffect3DBinding::getOption<Anchor3D, &Anchor3D::Options::minScale>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Anchor3D, &Anchor3D::Options::minScale>>)
        .property("maxScale", &lua::Binding::native<&ViewEffect3DBinding::getOption<Anchor3D, &Anchor3D::Options::maxScale>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Anchor3D, &Anchor3D::Options::maxScale>>)
        .property("fadeTime", &lua::Binding::native<&ViewEffect3DBinding::getOption<Anchor3D, &Anchor3D::Options::fadeTime>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Anchor3D, &Anchor3D::Options::fadeTime>>)
        .property("occlusionRadius", &lua::Binding::native<&ViewEffect3DBinding::getOption<Anchor3D, &Anchor3D::Options::occlusionRadius>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<Anchor3D, &Anchor3D::Options::occlusionRadius>>)
        .property("visibility", &lua::Binding::native<&getVisibility>)
        .meta("__eq", &lua::Userdata::equal<Anchor3D>)
        .install();
    // clang-format on
    luaL_getmetatable(L, lua::Type<Anchor3D>::kName);
    lua::GuiAnchorConverter::record<Anchor3D>(L, lua_gettop(L));
    lua_pop(L, 1);
}

} // namespace haylen::lua::graphics3d
