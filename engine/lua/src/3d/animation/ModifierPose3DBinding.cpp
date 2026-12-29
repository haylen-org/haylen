#include "3d/animation/ModifierPose3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "3d/animation/Skeleton3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation3d {

using haylen::animation3d::ModifierPose3D;

void ModifierPose3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedModifierPose3D>(L).property("boneCount", &lua::Binding::native<&boneCount>).property("deltaSeconds", &lua::Binding::native<&deltaSeconds>).property("world", &lua::Binding::native<&world>).property("target", &lua::Binding::native<&target>).function("findBone", &lua::Binding::native<&findBone>).function("transform", &lua::Binding::native<&transform>).function("setTransform", &lua::Binding::native<&setTransform>).function("modelTransform", &lua::Binding::native<&modelTransform>).function("setModelTransform", &lua::Binding::native<&setModelTransform>).function("rotateModel", &lua::Binding::native<&rotateModel>).function("boneAxis", &lua::Binding::native<&boneAxis>).function("castGround", &lua::Binding::native<&castGround>).install();
}

ModifierPose3D& ModifierPose3DBinding::check(lua_State* L) {
    const ScriptedModifierPose3D& self = lua::Userdata::check<ScriptedModifierPose3D>(L, 1);
    if (self.pose == nullptr) {
        throw std::logic_error("The pose of a skeleton modifier moves only while its \"apply\" function runs. Use the pose that each call receives.");
    }

    return *self.pose;
}

std::size_t ModifierPose3DBinding::readBone(lua_State* L, int index) {
    return Skeleton3DBinding::readBone(L, index, check(L).getSkeleton());
}

int ModifierPose3DBinding::boneCount(lua_State* L) {
    lua::Stack::push(L, check(L).getSkeleton().getBoneCount());
    return 1;
}

int ModifierPose3DBinding::deltaSeconds(lua_State* L) {
    lua::Stack::push(L, check(L).getDeltaSeconds());
    return 1;
}

int ModifierPose3DBinding::world(lua_State* L) {
    lua::Stack::push(L, check(L).getWorld());
    return 1;
}

int ModifierPose3DBinding::target(lua_State* L) {
    const ModifierPose3D& pose = check(L);
    const ScriptedModifierPose3D& self = lua::Userdata::check<ScriptedModifierPose3D>(L, 1);
    lua::Stack::push(L, pose.resolve(self.modifier->getTarget()));
    return 1;
}

int ModifierPose3DBinding::findBone(lua_State* L) {
    const std::optional<std::size_t> bone = check(L).findBone(lua::Stack::read<std::string_view>(L, 2));
    if (!bone) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *bone + 1);
    return 1;
}

int ModifierPose3DBinding::transform(lua_State* L) {
    lua::Stack::push(L, check(L).getTransform(readBone(L, 2)));
    return 1;
}

int ModifierPose3DBinding::setTransform(lua_State* L) {
    check(L).setTransform(readBone(L, 2), lua::Stack::read<haylen::math::Transform3D>(L, 3));
    return 0;
}

int ModifierPose3DBinding::modelTransform(lua_State* L) {
    lua::Stack::push(L, check(L).getModelTransform(readBone(L, 2)));
    return 1;
}

int ModifierPose3DBinding::setModelTransform(lua_State* L) {
    check(L).setModelTransform(readBone(L, 2), lua::Stack::read<haylen::math::Transform3D>(L, 3));
    return 0;
}

int ModifierPose3DBinding::rotateModel(lua_State* L) {
    check(L).rotateModel(readBone(L, 2), lua::Stack::read<haylen::math::Quat>(L, 3));
    return 0;
}

int ModifierPose3DBinding::boneAxis(lua_State* L) {
    lua::Stack::push(L, check(L).getBoneAxis(readBone(L, 2)));
    return 1;
}

int ModifierPose3DBinding::castGround(lua_State* L) {
    const haylen::math::Ray3D ray = lua::Stack::read<haylen::math::Ray3D>(L, 2);
    const std::vector<std::string> categories = lua_isnoneornil(L, 3) ? std::vector<std::string>{} : lua::Stack::read<std::vector<std::string>>(L, 3);
    const std::optional<haylen::animation3d::Ground3D::Hit> hit = check(L).castGround(ray, categories);
    if (!hit) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    lua::Stack::push(L, hit->point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, hit->normal);
    lua_setfield(L, -2, "normal");
    return 1;
}

} // namespace haylen::lua::animation3d
