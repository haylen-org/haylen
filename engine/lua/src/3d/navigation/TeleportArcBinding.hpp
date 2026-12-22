#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/navigation/TeleportArc3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::navigation3d::TeleportArc3D> {
    static constexpr const char* kName = "haylen.TeleportArc3D";
    using Storage = haylen::navigation3d::TeleportArc3D;
};

} // namespace haylen::lua

namespace haylen::lua::navigation3d {

// Installs the `TeleportArc3D` class of `haylen.navigation3d`, the arc of a teleport that falls from an aim until it meets a world of physics or a render world and lands on level ground or a navigation mesh.
class TeleportArcBinding final {
  public:
    static void install(lua_State* L);

    // Creates an arc with `navigation3d.newTeleportArc([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kFields{"speed", "gravity", "maxSeconds", "segments", "maxSlope", "meshDistance"};
    static constexpr std::array<std::string_view, 3> kTraceFields{"navMesh", "filter", "searchExtents"};
    static constexpr std::array<std::string_view, 2> kRenderFields{"layers", "hidden"};

    template <float haylen::navigation3d::TeleportArc3D::Options::* Field> static int getOption(lua_State* L);
    template <float haylen::navigation3d::TeleportArc3D::Options::* Field> static int setOption(lua_State* L);

    static int segments(lua_State* L);
    static int setSegments(lua_State* L);
    static int trace(lua_State* L);
    static int points(lua_State* L);
    static int hit(lua_State* L);
    static int landing(lua_State* L);
};

} // namespace haylen::lua::navigation3d
