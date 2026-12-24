#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "2d/animation/ScriptedModifierPose2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<lua::animation2d::ScriptedModifierPose2D> {
    static constexpr const char* kName = "haylen.ModifierPose2D";
    using Storage = lua::animation2d::ScriptedModifierPose2D;
};

} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs the `ModifierPose2D` class of `haylen.animation2d`, the pose that the `apply` function of a kind of skeleton modifier of a script moves: the places of the bones under their parents and in the space of the skeleton, the target of the modifier and the seconds of the update, with bones named or counted from one.
class ModifierPose2DBinding final {
  public:
    static void install(lua_State* L);

    // Pushes a place as the table `{x, y, rotation, scaleX, scaleY}`, and reads one at index over the place it starts from, whose fields stay where the table leaves them out.
    static void pushPlacement(lua_State* L, const haylen::nodes2d::NodePlacement2D& value);
    [[nodiscard]] static haylen::nodes2d::NodePlacement2D readPlacement(lua_State* L, int index, const haylen::nodes2d::NodePlacement2D& base);

  private:
    static constexpr std::array<std::string_view, 5> kPlacementFields{"x", "y", "rotation", "scaleX", "scaleY"};

    // The pose of the call that runs. Raises an error once the call ended.
    [[nodiscard]] static haylen::animation2d::ModifierPose2D& check(lua_State* L);

    [[nodiscard]] static std::size_t readBone(lua_State* L, int index);

    static int boneCount(lua_State* L);
    static int deltaSeconds(lua_State* L);
    static int world(lua_State* L);
    static int target(lua_State* L);
    static int findBone(lua_State* L);
    static int boneLength(lua_State* L);
    static int transform(lua_State* L);
    static int setTransform(lua_State* L);
    static int modelTransform(lua_State* L);
    static int setModelTransform(lua_State* L);
    static int rotateModel(lua_State* L);
};

} // namespace haylen::lua::animation2d
