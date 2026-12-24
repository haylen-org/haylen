#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/2d/animation/ClipPlayer2D.hpp"
#include "haylen/animation/LayerMode.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation2d::ClipPlayer2D> {
    static constexpr const char* kName = "haylen.ClipPlayer2D";
    using Storage = std::shared_ptr<haylen::animation2d::ClipPlayer2D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs the `ClipPlayer2D` class of `haylen.animation2d`, which plays one clip of a skeleton over time and samples it into poses.
class ClipPlayer2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a player with `animation2d.newClipPlayer(skeleton, clip, {loop, speed, paused, time})`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kPlayerFields{"loop", "speed", "paused", "time"};

    [[nodiscard]] static haylen::animation2d::ClipPlayer2D& check(lua_State* L);

    static int getClip(lua_State* L);
    static int setClip(lua_State* L);
    static int getTime(lua_State* L);
    static int setTime(lua_State* L);
    static int getSpeed(lua_State* L);
    static int setSpeed(lua_State* L);
    static int isPaused(lua_State* L);
    static int setPaused(lua_State* L);
    static int getLoop(lua_State* L);
    static int setLoop(lua_State* L);
    static int finished(lua_State* L);
    static int elapsed(lua_State* L);
    static int share(lua_State* L);
    static int update(lua_State* L);
    static int follow(lua_State* L);
    static int sample(lua_State* L);
    static int sampleAdditive(lua_State* L);
    static int on(lua_State* L);

    // Samples the clip into the pose of the arguments, mixed or added as the mode says.
    static int samplePose(lua_State* L, haylen::animation::LayerMode mode);
};

} // namespace haylen::lua::animation2d
