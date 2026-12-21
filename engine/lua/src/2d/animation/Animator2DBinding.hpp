#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>

#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation2d::Animator2D> {
    static constexpr const char* kName = "haylen.Animator2D";
    using Storage = std::shared_ptr<haylen::animation2d::Animator2D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs the `Animator2D` class of `haylen.animation2d`, which plays the clips of a skeleton on a pose in layers. Layers count from one in Lua.
class Animator2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an animator of a pose with `animation2d.newAnimator(pose)`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kPlayFields{"layer", "loop", "fade"};
    static constexpr std::array<std::string_view, 1> kTargetFields{"layer"};

    [[nodiscard]] static haylen::animation2d::Animator2D& check(lua_State* L);
    [[nodiscard]] static std::size_t readLayer(lua_State* L, int index);

    static int pose(lua_State* L);
    static int playing(lua_State* L);
    static int play(lua_State* L);
    static int stop(lua_State* L);
    static int setLayerWeight(lua_State* L);
    static int layerWeight(lua_State* L);
    static int layerClip(lua_State* L);
    static int layerTime(lua_State* L);
    static int setLayerTime(lua_State* L);
    static int update(lua_State* L);
    static int sample(lua_State* L);
    static int on(lua_State* L);

    // Plays a state graph on the layer of `graph:newPlayer(animator, {layer})`, the first without one.
    [[nodiscard]] static std::shared_ptr<haylen::animation::StateGraphPlayer::Target> makeTarget(lua_State* L, int object, int options);
};

} // namespace haylen::lua::animation2d
