#include "3d/animation/SkeletonModifier3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/animation/ModifierPose3DBinding.hpp"
#include "3d/animation/ScriptedModifierKind3D.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/SkeletonModifiers3D.hpp"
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

namespace haylen::lua::animation3d {

using haylen::animation3d::SkeletonModifier3D;

void SkeletonModifier3DBinding::install(lua_State* L) {
    lua::ClassBuilder<SkeletonModifier3D>(L).property("target", &lua::Binding::native<&getTarget>, &lua::Binding::native<&setTarget>).property("moving", &lua::Binding::native<&moving>).function("reset", &lua::Binding::native<&reset>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<SkeletonModifier3D>>).install();
    ModifierPose3DBinding::install(L);
}

int SkeletonModifier3DBinding::addKind(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 2, 3);
    auto kind = std::make_shared<ScriptedModifierKind3D>(L, name, listener.function);

    haylen::animation3d::SkeletonModifiers3D& registry = lua::Runtime::getEngine(L).getService<haylen::animation3d::Animation3DPlugin>().getSkeletonModifiers();
    haylen::core::Connection connection = registry.add(std::move(name), [kind](const haylen::core::JsonReader& description) { return kind->make(description); }, listener.lifetime);
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

int SkeletonModifier3DBinding::kinds(lua_State* L) {
    const std::vector<std::string> names = lua::Runtime::getEngine(L).getService<haylen::animation3d::Animation3DPlugin>().getSkeletonModifiers().getKinds();
    lua_createtable(L, static_cast<int>(names.size()), 0);
    for (std::size_t index = 0; index < names.size(); ++index) {
        lua::Stack::push(L, names[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

SkeletonModifier3D::Target SkeletonModifier3DBinding::readTarget(lua_State* L, int index) {
    if (lua_isnoneornil(L, index)) {
        return {};
    }

    if (const haylen::nodes3d::Node3D* node = lua::Userdata::test<haylen::nodes3d::Node3D>(L, index)) {
        return {.node = *node};
    }

    if (const haylen::math::Vec3* position = lua::Userdata::test<haylen::math::Vec3>(L, index)) {
        return {.transform = haylen::math::Transform3D{.position = *position}};
    }

    if (const haylen::math::Transform3D* transform = lua::Userdata::test<haylen::math::Transform3D>(L, index)) {
        return {.transform = *transform};
    }

    throw std::invalid_argument("The target of a skeleton modifier is a node, a position or a transform in the world, or nil for none.");
}

SkeletonModifier3D& SkeletonModifier3DBinding::check(lua_State* L) {
    return *lua::Userdata::checkShared<SkeletonModifier3D>(L, 1);
}

// The target reads as its node while the node lives, or else as its transform.
int SkeletonModifier3DBinding::getTarget(lua_State* L) {
    const SkeletonModifier3D::Target& target = check(L).getTarget();
    if (target.node.isValid()) {
        lua::nodes::NodeBinding::pushNode(L, target.node);
        return 1;
    }

    lua::Stack::push(L, target.transform);
    return 1;
}

int SkeletonModifier3DBinding::setTarget(lua_State* L) {
    check(L).setTarget(readTarget(L, 3));
    return 0;
}

int SkeletonModifier3DBinding::moving(lua_State* L) {
    lua::Stack::push(L, check(L).isMoving());
    return 1;
}

int SkeletonModifier3DBinding::reset(lua_State* L) {
    check(L).reset();
    return 0;
}

} // namespace haylen::lua::animation3d
