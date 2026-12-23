#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/math/Rect2D.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Adds the methods to the 3D tree of nodes that find its nodes by what they show: `raycast`, `pick` and `pickRect`.
class NodePicks3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kPickFields{"layers", "hidden", "destination", "throughUi", "threshold", "screenThreshold"};
    static constexpr std::array<std::string_view, 4> kRectFields{"layers", "hidden", "destination", "whole"};

    static int raycast(lua_State* L);
    static int pick(lua_State* L);
    static int pickRect(lua_State* L);

    // The destination of the options, or the visible design area of the screen, and what the options of a pick reach.
    [[nodiscard]] static haylen::math::Rect2D readDestination(lua_State* L, const std::optional<lua::Options>& fields);
    [[nodiscard]] static haylen::graphics3d::Graphics3DPlugin::PickOptions readReach(const std::optional<lua::Options>& fields);

    // Pushes the node that a ray met with the fields of the hit, or nil for none.
    static int pushNodeHit(lua_State* L, const std::optional<haylen::graphics3d::Graphics3DPlugin::NodeHit>& found);
};

} // namespace haylen::lua::graphics3d
