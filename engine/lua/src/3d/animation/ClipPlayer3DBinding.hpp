#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation3d::ClipPlayer3D> {
    static constexpr const char* kName = "haylen.ClipPlayer3D";
    using Storage = std::shared_ptr<haylen::animation3d::ClipPlayer3D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation3d {

// Installs the `ClipPlayer3D` class of `haylen.animation3d`, which plays one clip with its time, speed and loop mode, reads its values into a float buffer or one by one, and reports the events it passes and the end of a clip that plays once to listeners with owners.
class ClipPlayer3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a player with `newClipPlayer(clip[, {loop, speed, paused, time}])`.
    static int create(lua_State* L);

    // Pushes the value of the track of a target and a property among values that a sample of the clip wrote, or nil for a track the clip lacks.
    static void pushValue(lua_State* L, const haylen::animation3d::Clip3D& clip, std::span<const float> values, std::string_view target, std::string_view property);

  private:
    static constexpr std::array<std::string_view, 4> kFields{"loop", "speed", "paused", "time"};

    [[nodiscard]] static haylen::animation3d::ClipPlayer3D& check(lua_State* L);

    static int getClip(lua_State* L);
    static int setClip(lua_State* L);
    static int getTime(lua_State* L);
    static int setTime(lua_State* L);
    static int getSpeed(lua_State* L);
    static int setSpeed(lua_State* L);
    static int getPaused(lua_State* L);
    static int setPaused(lua_State* L);
    static int getLoop(lua_State* L);
    static int setLoop(lua_State* L);
    static int finished(lua_State* L);
    static int elapsed(lua_State* L);
    static int share(lua_State* L);
    static int wraps(lua_State* L);
    static int update(lua_State* L);
    static int follow(lua_State* L);
    static int readValues(lua_State* L);
    static int value(lua_State* L);
    static int on(lua_State* L);
};

} // namespace haylen::lua::animation3d
