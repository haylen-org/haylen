#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/3d/animation/Timeline3D.hpp"
#include "haylen/3d/animation/TimelinePlayer3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/lua/Type.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation3d::Timeline3D> {
    static constexpr const char* kName = "haylen.Timeline3D";
    using Storage = std::shared_ptr<haylen::animation3d::Timeline3D>;
};

template <> struct Type<haylen::animation3d::TimelinePlayer3D> {
    static constexpr const char* kName = "haylen.TimelinePlayer3D";
    using Storage = std::shared_ptr<haylen::animation3d::TimelinePlayer3D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation3d {

// Installs the `Timeline3D` and `TimelinePlayer3D` classes of `haylen.animation3d`: a sequence of clips, camera cuts, sounds, events and keys of properties over a subtree of nodes, and its player, which plays, pauses, stops and moves to a time, and reports the events it passes, its cuts to other cameras and the end of a sequence that plays once to listeners with owners.
class Timeline3DBinding final {
  public:
    static void install(lua_State* L);

    // Reads a sequence with `newTimeline(description)`, or loads the `.timeline` file of a package path with `newTimeline(path)`, which every load of the file shares.
    static int create(lua_State* L);

    // Creates a player with `newTimelinePlayer(timeline, root[, {loop, speed, paused, time}])`.
    static int createPlayer(lua_State* L);

    static void push(lua_State* L, std::shared_ptr<haylen::animation3d::Timeline3D> timeline);

  private:
    static constexpr std::array<std::string_view, 4> kFields{"loop", "speed", "paused", "time"};

    [[nodiscard]] static haylen::animation3d::TimelinePlayer3D& check(lua_State* L);

    // Reads the description table at the index, whose errors name the function that took it.
    [[nodiscard]] static haylen::animation3d::Timeline3D read(lua_State* L, int index, std::string_view function);

    static int name(lua_State* L);
    static int duration(lua_State* L);

    // Each lists the entries of the sequence in the form that `newTimeline` takes them, so a tool changes a list and makes a new sequence of it or replaces the sequence with it.
    static int clips(lua_State* L);
    static int cameras(lua_State* L);
    static int sounds(lua_State* L);
    static int events(lua_State* L);
    static int properties(lua_State* L);

    // Replaces the sequence with `timeline:replace(description)`, which every player of it follows at the time it reached. The errors of the listeners of a cut reach the caller.
    static int replace(lua_State* L);
    static int getTimeline(lua_State* L);
    static int getRoot(lua_State* L);
    static int getTime(lua_State* L);
    static int setTime(lua_State* L);
    static int getSpeed(lua_State* L);
    static int setSpeed(lua_State* L);
    static int getLoop(lua_State* L);
    static int setLoop(lua_State* L);
    static int paused(lua_State* L);
    static int finished(lua_State* L);
    static int camera(lua_State* L);
    static int play(lua_State* L);
    static int pause(lua_State* L);
    static int stop(lua_State* L);
    static int update(lua_State* L);
    static int on(lua_State* L);
    static void pushSegments(lua_State* L, std::span<const haylen::animation3d::Timeline3D::ClipSegment> segments);
    static void pushKeys(lua_State* L, std::span<const haylen::animation3d::Timeline3D::Key> keys);

    // Pushes an empty list for `count` entries, which `newTimeline` reads as a list even when it stays empty.
    static void pushList(lua_State* L, std::size_t count);
    template <typename T> static void setField(lua_State* L, const char* name, const T& value);
    static void pushCamera(lua_State* L, const haylen::nodes3d::Node3D& camera);
    static haylen::core::Connection listenForCuts(lua_State* L, haylen::animation3d::TimelinePlayer3D& player, const lua::Owners::Listener& listener);
};

} // namespace haylen::lua::animation3d
