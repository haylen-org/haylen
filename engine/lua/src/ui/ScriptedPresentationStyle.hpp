#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/ui/PresentationStyle.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::ui {

// A style of presentations that a script adds with `ui.addPresentationStyle`: its traits, the function `layout`, which returns where a presentation lays out and how it looks as a table, and the optional function `adapt`, which returns the name of the style that a presentation takes on a frame. The functions belong to the owner of the style, whose end removes the style.
class ScriptedPresentationStyle final : public haylen::ui::PresentationStyle {
  public:
    ScriptedPresentationStyle(lua_State* L, Traits value, std::shared_ptr<lua::Owners::Function> layOut, std::shared_ptr<lua::Owners::Function> adapter);

    [[nodiscard]] Traits getTraits() const override {
        return traits;
    }
    [[nodiscard]] std::string adapt(const haylen::ui::Presentation& presentation, const Frame& frame) const override;
    [[nodiscard]] Layout layout(const haylen::ui::Presentation& presentation, const Frame& frame) const override;

  private:
    static constexpr std::array<std::string_view, 11> kLayoutFields{"area", "surface", "radii", "grabber", "arrow", "arrowUp", "behindScale", "backdrop", "shadow", "background", "drag"};

    // Pushes the frame as one table, with the options of the presentation that its style reads.
    void pushFrame(const haylen::ui::Presentation& presentation, const Frame& frame) const;

    lua_State* state;
    Traits traits;
    std::shared_ptr<lua::Owners::Function> layOut;
    std::shared_ptr<lua::Owners::Function> adapter;
};

} // namespace haylen::lua::ui
