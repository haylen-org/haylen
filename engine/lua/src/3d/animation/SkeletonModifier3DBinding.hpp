#pragma once

#include <memory>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation3d::SkeletonModifier3D> {
    static constexpr const char* kName = "haylen.SkeletonModifier3D";
    using Storage = std::shared_ptr<haylen::animation3d::SkeletonModifier3D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation3d {

// Installs the `SkeletonModifier3D` class of `haylen.animation3d`, a step of procedural animation of an animator with its target, and the functions that add the kinds of modifiers of scripts and list every kind.
class SkeletonModifier3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds a kind of skeleton modifier with `addModifierKind(name, factory[, {owner}])`, whose factory makes the table of a modifier from its description, and returns its connection.
    static int addKind(lua_State* L);

    // Returns the names of the kinds of skeleton modifiers with `modifierKinds()`.
    static int kinds(lua_State* L);

    // Reads a target: a node, a position or a transform in the world, or nil for none.
    [[nodiscard]] static haylen::animation3d::SkeletonModifier3D::Target readTarget(lua_State* L, int index);

  private:
    [[nodiscard]] static haylen::animation3d::SkeletonModifier3D& check(lua_State* L);

    static int getTarget(lua_State* L);
    static int setTarget(lua_State* L);
    static int moving(lua_State* L);
    static int reset(lua_State* L);
};

} // namespace haylen::lua::animation3d
