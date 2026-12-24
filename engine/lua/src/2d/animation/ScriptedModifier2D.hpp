#pragma once

#include <lua.hpp>

#include <memory>

#include "haylen/2d/animation/SkeletonModifier2D.hpp"

namespace haylen::lua::animation2d {

class ScriptedModifierKind2D;

// A skeleton modifier of a kind that a script added, whose table of functions its kind keeps. It moves nothing once its kind is gone, as the functions of a script never run for an owner that ended.
class ScriptedModifier2D final : public haylen::animation2d::SkeletonModifier2D {
  public:
    ScriptedModifier2D(std::weak_ptr<ScriptedModifierKind2D> kind, lua_Integer table) noexcept;
    ~ScriptedModifier2D() override;

    ScriptedModifier2D(const ScriptedModifier2D&) = delete;
    ScriptedModifier2D& operator=(const ScriptedModifier2D&) = delete;

    // A kind of a script finds the bones it moves by name in `apply`, so binding checks nothing.
    void bind(const haylen::animation2d::Skeleton2D& skeleton) override;
    void apply(haylen::animation2d::ModifierPose2D& pose) override;
    [[nodiscard]] bool isMoving() const override;
    void reset() override;

  private:
    std::weak_ptr<ScriptedModifierKind2D> owner;
    lua_Integer key;
};

} // namespace haylen::lua::animation2d
