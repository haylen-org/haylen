#pragma once

#include <lua.hpp>

#include <memory>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"

namespace haylen::lua::animation3d {

class ScriptedModifierKind3D;

// A skeleton modifier of a kind that a script added, whose table of functions its kind keeps. It moves nothing once its kind is gone, as the functions of a script never run for an owner that ended.
class ScriptedModifier3D final : public haylen::animation3d::SkeletonModifier3D {
  public:
    ScriptedModifier3D(std::weak_ptr<ScriptedModifierKind3D> kind, lua_Integer table) noexcept;
    ~ScriptedModifier3D() override;

    ScriptedModifier3D(const ScriptedModifier3D&) = delete;
    ScriptedModifier3D& operator=(const ScriptedModifier3D&) = delete;

    // A kind of a script finds the bones it moves by name in `apply`, so binding checks nothing.
    void bind(const haylen::animation3d::Skeleton3D& skeleton) override;
    void apply(haylen::animation3d::ModifierPose3D& pose) override;
    [[nodiscard]] bool isMoving() const override;
    void reset() override;

  private:
    std::weak_ptr<ScriptedModifierKind3D> owner;
    lua_Integer key;
};

} // namespace haylen::lua::animation3d
