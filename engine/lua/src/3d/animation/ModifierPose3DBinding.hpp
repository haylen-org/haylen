#pragma once

#include "3d/animation/ScriptedModifierPose3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<lua::animation3d::ScriptedModifierPose3D> {
    static constexpr const char* kName = "haylen.ModifierPose3D";
    using Storage = lua::animation3d::ScriptedModifierPose3D;
};

} // namespace haylen::lua

namespace haylen::lua::animation3d {

// Installs the `ModifierPose3D` class of `haylen.animation3d`, the pose that the `apply` function of a kind of skeleton modifier of a script moves: the local transforms of the bones, their transforms in the space of the skeleton, the target of the modifier, the seconds of the update and the ground under the animator, with bones named or counted from one.
class ModifierPose3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    // The pose of the call that runs. Raises an error once the call ended.
    [[nodiscard]] static haylen::animation3d::ModifierPose3D& check(lua_State* L);

    [[nodiscard]] static std::size_t readBone(lua_State* L, int index);

    static int boneCount(lua_State* L);
    static int deltaSeconds(lua_State* L);
    static int world(lua_State* L);
    static int target(lua_State* L);
    static int findBone(lua_State* L);
    static int transform(lua_State* L);
    static int setTransform(lua_State* L);
    static int modelTransform(lua_State* L);
    static int setModelTransform(lua_State* L);
    static int rotateModel(lua_State* L);
    static int boneAxis(lua_State* L);
    static int castGround(lua_State* L);
};

} // namespace haylen::lua::animation3d
