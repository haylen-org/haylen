#pragma once

#include <memory>

#include "haylen/3d/animation/AnimatorGroup3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation3d::AnimatorGroup3D> {
    static constexpr const char* kName = "haylen.AnimatorGroup3D";
    using Storage = std::shared_ptr<haylen::animation3d::AnimatorGroup3D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation3d {

// Installs the `AnimatorGroup3D` class of `haylen.animation3d`, animators that the app controls together: the clip, the pause, the speed and its changes, the loop mode, the holding of the last pose and the time reach every animator of the group at once.
class AnimatorGroup3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an empty group with `newAnimatorGroup()`.
    static int create(lua_State* L);

  private:
    [[nodiscard]] static haylen::animation3d::AnimatorGroup3D& check(lua_State* L);

    static int add(lua_State* L);
    static int remove(lua_State* L);
    static int animators(lua_State* L);
    static int getClip(lua_State* L);
    static int setClip(lua_State* L);
    static int getPaused(lua_State* L);
    static int setPaused(lua_State* L);
    static int getSpeed(lua_State* L);
    static int setSpeed(lua_State* L);
    static int fadeSpeed(lua_State* L);
    static int getLoop(lua_State* L);
    static int setLoop(lua_State* L);
    static int getHolding(lua_State* L);
    static int setHolding(lua_State* L);
    static int getTime(lua_State* L);
    static int setTime(lua_State* L);
};

} // namespace haylen::lua::animation3d
