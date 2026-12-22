#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/ui/NavigationEffect.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::ui {

// An effect of the transitions of the navigation that a script adds with `ui.addNavigationEffect`, whose function returns how a screen draws at a point of its transition as a table of `offset`, `scale`, `opacity` and `tint`, each of which keeps the value of a screen at rest when it is missing. The function belongs to the owner of the effect, whose end removes the effect.
class ScriptedNavigationEffect final : public haylen::ui::NavigationEffect {
  public:
    ScriptedNavigationEffect(lua_State* L, std::shared_ptr<lua::Owners::Function> function);

    [[nodiscard]] haylen::ui::Transform pose(const Frame& frame) const override;

  private:
    static constexpr std::array<std::string_view, 4> kPoseFields{"offset", "scale", "opacity", "tint"};

    lua_State* state;
    std::shared_ptr<lua::Owners::Function> poser;
};

} // namespace haylen::lua::ui
