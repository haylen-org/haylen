#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

class Context;
class Painter;
class Popup;

// The themed list that combos, menu buttons and context menus open in a popup, with one row per item for the pointer, the keyboard, gamepads and remotes.
class PopupList final {
  public:
    // Draws the popup next to its anchor when it is open, and returns the item picked this frame, which also closes it. The current item starts with the focus.
    [[nodiscard]] static std::optional<std::string> draw(Context& context, Popup& popup, const std::vector<ChoiceItem>& items, std::string_view current, const math::Rect2D& anchor, float minimumWidth);

    [[nodiscard]] static float getRowHeight(Context& context, bool captioned);

  private:
    static void paintRow(Painter& painter, Context& context, const math::Rect2D& row, const ChoiceItem& item, InteractionState state, bool selected, const std::array<float, 4>& radii);
    [[nodiscard]] static float measureWidth(Context& context, const std::vector<ChoiceItem>& items);
};

} // namespace haylen::ui
