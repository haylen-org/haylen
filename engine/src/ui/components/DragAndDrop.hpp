#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <imgui.h>

#include "haylen/math/Rect.hpp"

namespace haylen::ui {

class Component;
class Context;

// Moves items between slot grids and lists, in one GUI or between GUIs. The pointer drags them through the drag of the UI context once the gesture arena gives the press of an item to the drag of its node, which the mouse and a pen win past the slop and a finger after a long press, and the keyboard, gamepads and remotes carry them: accept picks the focused item up, the focus moves, and accept drops it. Components only report the move, so the app changes its own data.
class DragAndDrop final {
  public:
    // What a component learns about the item it drew last: whether the player picked it up or drags it, whether something is carried or dragged over it, and the node and entry dropped on it.
    struct Result {
        bool picked = false;
        bool dragged = false;
        bool hovering = false;
        std::optional<std::pair<std::string, std::string>> dropped;
    };

    // Runs after the part of an entry is drawn: drags it while the press of the part won the drag of the component, takes pointer drops on it, and picks up or drops carried items when the player activates it with accept, unless `carries` leaves that accept to the component.
    [[nodiscard]] static Result handle(Context& context, const Component& component, std::string_view entry, std::string_view image, ImGuiID part, const math::Rect& bounds, bool carries = true);

    // Draws the picture of a carried item over the focused entry, so the player sees what moves.
    static void drawCarried(Context& context, ImGuiID item, const math::Rect& bounds);

    // Puts back an item carried from a component that stopped drawing, so nothing drops an item whose source is gone.
    static void dropCarriedFrom(Context& context, const Component& component);

  private:
    // The background of the picture of a drag is lighter than that of a tooltip, so the picture reads as something that moves.
    static constexpr float kPictureBackgroundAlpha = 0.6F;

    static void drawPicture(Context& context, std::string_view image, const math::Rect& bounds);
};

} // namespace haylen::ui
