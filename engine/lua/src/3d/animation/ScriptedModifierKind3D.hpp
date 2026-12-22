#pragma once

#include <lua.hpp>

#include <memory>
#include <string>

#include "3d/animation/ScriptedModifierPose3D.hpp"
#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/lua/Reference.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation3d {

// A kind of skeleton modifier that a script adds with `animation3d.addModifierKind`, whose function makes the table of each modifier from its description. The kind keeps the tables of its modifiers until each modifier goes, and it goes itself when its connection or its owner ends or the 3D animation plugin stops, which happens while the Lua state is open, so every modifier of the kind holds it weakly and moves nothing once it is gone.
class ScriptedModifierKind3D final : public std::enable_shared_from_this<ScriptedModifierKind3D> {
  public:
    ScriptedModifierKind3D(lua_State* L, std::string kindName, std::shared_ptr<lua::Owners::Function> factory);

    ScriptedModifierKind3D(const ScriptedModifierKind3D&) = delete;
    ScriptedModifierKind3D& operator=(const ScriptedModifierKind3D&) = delete;

    // Calls the function of the kind with the description as a table and keeps the table it returns, which needs the function `apply` and may hold the functions `reset` and `moving`. Throws `std::invalid_argument` for a result of another shape, and `core::AppError` as the function fails.
    [[nodiscard]] std::shared_ptr<haylen::animation3d::SkeletonModifier3D> make(const haylen::core::JsonReader& description);

    // Calls `apply` of the table of the modifier with the pose, which it lends for the call alone.
    void apply(lua_Integer modifier, const haylen::animation3d::SkeletonModifier3D& owner, haylen::animation3d::ModifierPose3D& pose);

    // Calls `moving` of the table of the modifier, or answers `false` without one.
    [[nodiscard]] bool isMoving(lua_Integer modifier) const;

    // Calls `reset` of the table of the modifier when it has one.
    void reset(lua_Integer modifier);

    // Lets the table of a modifier that went go.
    void forget(lua_Integer modifier) noexcept;

  private:
    // Pushes the function of the field of the table of the modifier and returns `true`, or pushes nothing and returns `false` without one.
    [[nodiscard]] bool pushFunction(lua_Integer modifier, const char* field) const;

    // Checks that the field of the table at index holds a function, or nothing when it is optional.
    void checkFunction(int table, const char* field, bool required) const;

    std::string name;
    lua_State* main;
    std::shared_ptr<lua::Owners::Function> function;
    lua::Reference tables;
    lua::Reference poseValue;
    ScriptedModifierPose3D* lent = nullptr;
    lua_Integer count = 0;
};

} // namespace haylen::lua::animation3d
