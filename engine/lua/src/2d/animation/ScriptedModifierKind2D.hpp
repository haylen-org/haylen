#pragma once

#include <lua.hpp>

#include <memory>
#include <string>

#include "2d/animation/ScriptedModifierPose2D.hpp"
#include "animation/ScriptedModifierTables.hpp"
#include "haylen/2d/animation/ModifierPose2D.hpp"
#include "haylen/2d/animation/SkeletonModifier2D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/lua/Reference.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation2d {

// A kind of skeleton modifier that a script adds with `animation2d.addModifierKind`, whose function makes the table of each modifier from its description. The kind keeps the tables of its modifiers until each modifier goes, and it goes itself when its connection or its owner ends or the 2D animation plugin stops, which happens while the Lua state is open, so every modifier of the kind holds it weakly and moves nothing once it is gone.
class ScriptedModifierKind2D final : public std::enable_shared_from_this<ScriptedModifierKind2D> {
  public:
    ScriptedModifierKind2D(lua_State* L, std::string kindName, std::shared_ptr<lua::Owners::Function> factory);

    ScriptedModifierKind2D(const ScriptedModifierKind2D&) = delete;
    ScriptedModifierKind2D& operator=(const ScriptedModifierKind2D&) = delete;

    // Makes a modifier from its description, with the errors of `lua::animation::ScriptedModifierTables::make`.
    [[nodiscard]] std::shared_ptr<haylen::animation2d::SkeletonModifier2D> make(const haylen::core::JsonReader& description);

    // Calls `apply` of the table of the modifier with the pose, which it lends for the call alone.
    void apply(lua_Integer modifier, const haylen::animation2d::SkeletonModifier2D& owner, haylen::animation2d::ModifierPose2D& pose);

    [[nodiscard]] const lua::animation::ScriptedModifierTables& getTables() const noexcept {
        return tables;
    }

  private:
    lua::animation::ScriptedModifierTables tables;
    lua::Reference poseValue;
    ScriptedModifierPose2D* lent = nullptr;
};

} // namespace haylen::lua::animation2d
