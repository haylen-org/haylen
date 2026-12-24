#pragma once

#include <memory>

#include "haylen/2d/animation/SkeletonModifier2D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation2d::SkeletonModifier2D> {
    static constexpr const char* kName = "haylen.SkeletonModifier2D";
    using Storage = std::shared_ptr<haylen::animation2d::SkeletonModifier2D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs the `SkeletonModifier2D` class of `haylen.animation2d`, a step of procedural animation of an animator with its target, and the functions that add the kinds of modifiers of scripts and list every kind.
class SkeletonModifier2DBinding final {
  public:
    static void install(lua_State* L);

    // Adds a kind of skeleton modifier with `addModifierKind(name, factory[, {owner}])`, whose factory makes the table of a modifier from its description, and returns its connection.
    static int addKind(lua_State* L);

    // Returns the names of the kinds of skeleton modifiers with `modifierKinds()`.
    static int kinds(lua_State* L);

    // Reads a target: a node, a position or the table `{x, y, rotation, scaleX, scaleY}` of a place in the world, or nil for none.
    [[nodiscard]] static haylen::animation2d::SkeletonModifier2D::Target readTarget(lua_State* L, int index);

  private:
    [[nodiscard]] static haylen::animation2d::SkeletonModifier2D& check(lua_State* L);

    static int getTarget(lua_State* L);
    static int setTarget(lua_State* L);
    static int moving(lua_State* L);
    static int reset(lua_State* L);
};

} // namespace haylen::lua::animation2d
