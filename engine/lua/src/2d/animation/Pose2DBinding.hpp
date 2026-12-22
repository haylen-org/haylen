#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::graphics2d {
class SkeletonRenderer2D;
}

namespace haylen::lua {

template <> struct Type<haylen::animation2d::Pose2D> {
    static constexpr const char* kName = "haylen.Pose2D";
    using Storage = std::shared_ptr<haylen::animation2d::Pose2D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs the `Pose2D` class of `haylen.animation2d`, the state of one character of a skeleton, which animators and clip players pose and which draws its slots.
class Pose2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a pose at the rest pose of a skeleton with `animation2d.newPose(skeleton, {skin, x, y, rotation, scaleX, scaleY, color})`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 7> kPoseFields{"skin", "x", "y", "rotation", "scaleX", "scaleY", "color"};

    // The skeleton renderer of the engine of the state, which every pose of Lua draws and measures through.
    [[nodiscard]] static haylen::graphics2d::SkeletonRenderer2D& getRenderer(lua_State* L);
    [[nodiscard]] static haylen::animation2d::Pose2D& check(lua_State* L);

    static int skeleton(lua_State* L);
    static int getSkin(lua_State* L);
    static int setSkin(lua_State* L);
    static int setAttachment(lua_State* L);
    static int bone(lua_State* L);
    static int setIkTarget(lua_State* L);
    static int clearIkTarget(lua_State* L);
    static int setIkMix(lua_State* L);
    static int setRest(lua_State* L);
    static int computeWorldTransforms(lua_State* L);
    static int point(lua_State* L);
    static int channel(lua_State* L);
    static int setChannelRest(lua_State* L);
    static int bounds(lua_State* L);
    static int draw(lua_State* L);
};

} // namespace haylen::lua::animation2d
