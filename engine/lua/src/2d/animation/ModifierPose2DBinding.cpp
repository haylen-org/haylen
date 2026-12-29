#include "2d/animation/ModifierPose2DBinding.hpp"

#include <lua.hpp>

#include <format>
#include <optional>
#include <stdexcept>

#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation2d {

using haylen::animation2d::ModifierPose2D;
using haylen::nodes2d::NodePlacement2D;

void ModifierPose2DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedModifierPose2D>(L).property("boneCount", &lua::Binding::native<&boneCount>).property("deltaSeconds", &lua::Binding::native<&deltaSeconds>).property("world", &lua::Binding::native<&world>).property("target", &lua::Binding::native<&target>).function("findBone", &lua::Binding::native<&findBone>).function("boneLength", &lua::Binding::native<&boneLength>).function("transform", &lua::Binding::native<&transform>).function("setTransform", &lua::Binding::native<&setTransform>).function("modelTransform", &lua::Binding::native<&modelTransform>).function("setModelTransform", &lua::Binding::native<&setModelTransform>).function("rotateModel", &lua::Binding::native<&rotateModel>).install();
}

void ModifierPose2DBinding::pushPlacement(lua_State* L, const NodePlacement2D& value) {
    lua_createtable(L, 0, static_cast<int>(kPlacementFields.size()));
    lua::Stack::push(L, value.position.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, value.position.y);
    lua_setfield(L, -2, "y");
    lua::Stack::push(L, value.rotation);
    lua_setfield(L, -2, "rotation");
    lua::Stack::push(L, value.scale.x);
    lua_setfield(L, -2, "scaleX");
    lua::Stack::push(L, value.scale.y);
    lua_setfield(L, -2, "scaleY");
}

NodePlacement2D ModifierPose2DBinding::readPlacement(lua_State* L, int index, const NodePlacement2D& base) {
    const lua::Options fields(L, index, {kPlacementFields});
    NodePlacement2D value = base;
    fields.read("x", value.position.x);
    fields.read("y", value.position.y);
    fields.read("rotation", value.rotation);
    fields.read("scaleX", value.scale.x);
    fields.read("scaleY", value.scale.y);
    return value;
}

ModifierPose2D& ModifierPose2DBinding::check(lua_State* L) {
    const ScriptedModifierPose2D& self = lua::Userdata::check<ScriptedModifierPose2D>(L, 1);
    if (self.pose == nullptr) {
        throw std::logic_error("The pose of a skeleton modifier moves only while its \"apply\" function runs. Use the pose that each call receives.");
    }

    return *self.pose;
}

std::size_t ModifierPose2DBinding::readBone(lua_State* L, int index) {
    const haylen::animation2d::Skeleton2D& skeleton = check(L).getSkeleton();
    if (lua_type(L, index) == LUA_TSTRING) {
        const std::string_view name = lua::Stack::read<std::string_view>(L, index);
        const std::optional<std::size_t> bone = skeleton.findBone(name);
        if (!bone) {
            throw std::invalid_argument(std::format("The skeleton has no bone \"{}\".", name));
        }

        return *bone;
    }

    const lua_Integer place = lua::Stack::read<lua_Integer>(L, index);
    const std::size_t count = skeleton.getBones().size();
    if (place < 1 || static_cast<std::size_t>(place) > count) {
        throw std::invalid_argument(std::format("The skeleton has {} bones, counted from 1, so it has no bone {}.", count, place));
    }

    return static_cast<std::size_t>(place - 1);
}

int ModifierPose2DBinding::boneCount(lua_State* L) {
    lua::Stack::push(L, check(L).getSkeleton().getBones().size());
    return 1;
}

int ModifierPose2DBinding::deltaSeconds(lua_State* L) {
    lua::Stack::push(L, check(L).getDeltaSeconds());
    return 1;
}

int ModifierPose2DBinding::world(lua_State* L) {
    lua::Stack::push(L, check(L).getWorld());
    return 1;
}

int ModifierPose2DBinding::target(lua_State* L) {
    const ModifierPose2D& pose = check(L);
    const ScriptedModifierPose2D& self = lua::Userdata::check<ScriptedModifierPose2D>(L, 1);
    pushPlacement(L, pose.resolve(self.modifier->getTarget()));
    return 1;
}

int ModifierPose2DBinding::findBone(lua_State* L) {
    const std::optional<std::size_t> bone = check(L).findBone(lua::Stack::read<std::string_view>(L, 2));
    if (!bone) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *bone + 1);
    return 1;
}

int ModifierPose2DBinding::boneLength(lua_State* L) {
    lua::Stack::push(L, check(L).getSkeleton().getBones()[readBone(L, 2)].length);
    return 1;
}

int ModifierPose2DBinding::transform(lua_State* L) {
    pushPlacement(L, check(L).getTransform(readBone(L, 2)));
    return 1;
}

int ModifierPose2DBinding::setTransform(lua_State* L) {
    ModifierPose2D& pose = check(L);
    const std::size_t bone = readBone(L, 2);
    pose.setTransform(bone, readPlacement(L, 3, pose.getTransform(bone)));
    return 0;
}

int ModifierPose2DBinding::modelTransform(lua_State* L) {
    pushPlacement(L, check(L).getModelTransform(readBone(L, 2)));
    return 1;
}

int ModifierPose2DBinding::setModelTransform(lua_State* L) {
    ModifierPose2D& pose = check(L);
    const std::size_t bone = readBone(L, 2);
    pose.setModelTransform(bone, readPlacement(L, 3, pose.getModelTransform(bone)));
    return 0;
}

int ModifierPose2DBinding::rotateModel(lua_State* L) {
    check(L).rotateModel(readBone(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

} // namespace haylen::lua::animation2d
