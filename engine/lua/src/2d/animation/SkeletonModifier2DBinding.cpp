#include "2d/animation/SkeletonModifier2DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/animation/ModifierPose2DBinding.hpp"
#include "2d/animation/ScriptedModifierKind2D.hpp"
#include "2d/nodes/Nodes2DBinding.hpp"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/animation/SkeletonModifiers2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "nodes/NodeBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation2d {

using haylen::animation2d::SkeletonModifier2D;

void SkeletonModifier2DBinding::install(lua_State* L) {
    lua::ClassBuilder<SkeletonModifier2D>(L).property("target", &lua::Binding::native<&getTarget>, &lua::Binding::native<&setTarget>).property("moving", &lua::Binding::native<&moving>).function("reset", &lua::Binding::native<&reset>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<SkeletonModifier2D>>).install();
    ModifierPose2DBinding::install(L);
}

int SkeletonModifier2DBinding::addKind(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 2, 3);
    auto kind = std::make_shared<ScriptedModifierKind2D>(L, name, listener.function);

    haylen::animation2d::SkeletonModifiers2D& registry = lua::Runtime::getEngine(L).getService<haylen::animation2d::Animation2DPlugin>().getSkeletonModifiers();
    haylen::core::Connection connection = registry.add(std::move(name), [kind](const haylen::core::JsonReader& description) { return kind->make(description); }, listener.lifetime);
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

int SkeletonModifier2DBinding::kinds(lua_State* L) {
    const std::vector<std::string> names = lua::Runtime::getEngine(L).getService<haylen::animation2d::Animation2DPlugin>().getSkeletonModifiers().getKinds();
    lua_createtable(L, static_cast<int>(names.size()), 0);
    for (std::size_t index = 0; index < names.size(); ++index) {
        lua::Stack::push(L, names[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

SkeletonModifier2D::Target SkeletonModifier2DBinding::readTarget(lua_State* L, int index) {
    if (lua_isnoneornil(L, index)) {
        return {};
    }

    if (const haylen::nodes2d::Node2D* node = lua::Userdata::test<haylen::nodes2d::Node2D>(L, index)) {
        return {.node = *node};
    }

    // A vector, or a list of two numbers, names a position alone.
    const int value = lua_absindex(L, index);
    const bool listed = lua_istable(L, value) && lua_rawlen(L, value) > 0;
    if (listed || lua::Userdata::test<haylen::math::Vec2>(L, value) != nullptr) {
        return {.transform = {.position = lua::Stack::read<haylen::math::Vec2>(L, value)}};
    }
    if (lua_istable(L, value)) {
        return {.transform = ModifierPose2DBinding::readPlacement(L, value, {})};
    }

    throw std::invalid_argument("The target of a skeleton modifier is a node, a position or a table {x, y, rotation, scaleX, scaleY} of a place in the world, or nil for none.");
}

SkeletonModifier2D& SkeletonModifier2DBinding::check(lua_State* L) {
    return *lua::Userdata::checkShared<SkeletonModifier2D>(L, 1);
}

// The target reads as its node while the node lives, or else as the table of its place.
int SkeletonModifier2DBinding::getTarget(lua_State* L) {
    const SkeletonModifier2D::Target& target = check(L).getTarget();
    if (target.node.isValid()) {
        lua::nodes::NodeBinding::pushNode(L, target.node);
        return 1;
    }

    ModifierPose2DBinding::pushPlacement(L, target.transform);
    return 1;
}

int SkeletonModifier2DBinding::setTarget(lua_State* L) {
    check(L).setTarget(readTarget(L, 3));
    return 0;
}

int SkeletonModifier2DBinding::moving(lua_State* L) {
    lua::Stack::push(L, check(L).isMoving());
    return 1;
}

int SkeletonModifier2DBinding::reset(lua_State* L) {
    check(L).reset();
    return 0;
}

} // namespace haylen::lua::animation2d
