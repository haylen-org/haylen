#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/3d/graphics/Anchor3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Anchor3D> {
    static constexpr const char* kName = "haylen.Anchor3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Anchor3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Anchor3D` class of `haylen.graphics3d`, which places a GUI of `haylen.ui` over a point of a 3D world as a camera sees it through `gui:anchorTo(anchor)`. An anchor keeps its camera and its target alive, and the 3D renderer measures its occlusion while Lua holds it.
class Anchor3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an anchor with `newAnchor(camera, target[, options])`, whose target is a `Vec3`, a `Node3D` or a `MeshInstance3D` and whose options are the properties of an anchor.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 11> kFields{"offset", "leader", "occlusion", "clampToScreen", "arrow", "pivot", "scaleDistance", "minScale", "maxScale", "fadeTime", "occlusionRadius"};

    static constexpr std::array<std::string_view, 2> kLeaderFields{"color", "width"};

    // Reads a leader at the index: `true` for the line of the defaults, a table of its color and width, or `false` or nil for none.
    [[nodiscard]] static std::optional<haylen::graphics3d::Anchor3D::LeaderStyle> readLeader(lua_State* L, int index);

    // Reads the target at the index, which raises an argument error for any other value.
    [[nodiscard]] static haylen::graphics3d::Anchor3D::Target readTarget(lua_State* L, int index);

    static int getCamera(lua_State* L);
    static int getTarget(lua_State* L);
    static int setTarget(lua_State* L);
    static int getVisibility(lua_State* L);
    static int getLeader(lua_State* L);
    static int setLeader(lua_State* L);
};

} // namespace haylen::lua::graphics3d
