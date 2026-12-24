#pragma once

#include <array>
#include <cstdint>

#include "haylen/3d/nodes/Path3D.hpp"
#include "haylen/3d/nodes/PathFollower3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::nodes3d::Path3D> {
    static constexpr const char* kName = "haylen.Path3D";
    using Storage = haylen::nodes3d::Path3D;
};

template <> struct Type<haylen::nodes3d::PathFollower3D> {
    static constexpr const char* kName = "haylen.PathFollower3D";
    using Storage = haylen::nodes3d::PathFollower3D;
};

} // namespace haylen::lua

namespace haylen::lua::nodes3d {

// Installs the classes `Path3D` and `PathFollower3D` of `haylen.nodes3d`, the curves that the nodes with a `path3d` component hold and the nodes with a `pathFollower3d` component that travel them.
class Path3DBinding final {
  public:
    // What `follower:on` listens to.
    enum class Event : std::uint8_t {
        Complete,
        Loop,
    };

    static void install(lua_State* L);

    // Return the path of a `path3d` component with `path(component)` and the follower of a `pathFollower3d` component with `pathFollower(component)`.
    static int createPath(lua_State* L);
    static int createFollower(lua_State* L);

  private:
    static int getPathComponent(lua_State* L);
    static int getSpline(lua_State* L);
    static int setSpline(lua_State* L);

    // Returns the place in the world at a distance along the path with `place(distance)`, as `{position, rotation}`.
    static int getPlace(lua_State* L);

    static int getFollowerComponent(lua_State* L);
    static int getFollowerPath(lua_State* L);

    // Hears a follower with `on(event, listener[, {owner}])`, where the event is `complete` or `loop`, with `{distance, passes}`.
    static int on(lua_State* L);
};

} // namespace haylen::lua::nodes3d

namespace haylen::core {

template <> struct EnumNames<haylen::lua::nodes3d::Path3DBinding::Event> : EnumTable<haylen::lua::nodes3d::Path3DBinding::Event> {
    static constexpr std::array<Entry, 2> kNames{{{"complete", Value::Complete}, {"loop", Value::Loop}}};
};

} // namespace haylen::core
