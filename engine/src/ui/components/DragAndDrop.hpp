#pragma once

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/ItemStack.hpp"

namespace haylen::ui {

// Moves the entries of slot grids and lists, in one GUI or between GUIs, through the drag session of the UI. The pointer drags an entry of a draggable node once the gesture arena gives the press of the entry to the drag of its node, which the mouse and a pen win past the slop and a finger after a long press, and the keyboard, gamepads, remotes and screen readers carry it: accept picks the focused entry up, the focus moves, and accept drops it. An entry drops only on a node whose `accepts` names its type. Components only report the move, so the app changes its own data.
class DragAndDrop final {
  public:
    // What a component learns about the item it drew last: whether the player picked it up or drags it, whether something is carried or dragged over it, how far the pointer took it from its place, where the component draws it above every GUI, and the node and entry dropped on it.
    struct Result {
        bool picked = false;
        bool dragged = false;
        bool hovering = false;
        std::optional<math::Vec2> lifted;
        std::optional<std::pair<std::string, std::string>> dropped;
    };

    // Runs after the part of an entry is drawn: drags it while the press of the part won the drag of the component, takes the drops of the pointer on it, and picks up or drops carried entries when the player activates it with accept, unless `carries` leaves that accept to the component.
    [[nodiscard]] static Result handle(Context& context, const Component& component, std::string_view entry, std::string_view image, ItemStack::Id part, const math::Rect2D& bounds, bool carries = true);

    // Takes the payloads of a type that the component accepts on a part of it: those that the pointer drops over the bounds, and the one that the focus carries once accept presses the part, which a place for the pointer alone gives as 0.
    [[nodiscard]] static Result receive(Context& context, const Component& component, ItemStack::Id part, const math::Rect2D& bounds);

    // Puts back the entry that the focus carries from the component once the component no longer has it, such as an item that the app took out of a chest meanwhile, so nothing drops an entry that is gone.
    template <typename Entries> static void keepCarried(Context& context, const Component& component, const Entries& entries) {
        DragSession& drag = context.getDrag();
        if (!drag.isCarried() || !drag.isFrom(component.getId())) {
            return;
        }

        const std::string& carried = drag.getPayload().item;
        if (std::ranges::none_of(entries, [&carried](const auto& entry) { return entry.id == carried; })) {
            drag.cancel();
        }
    }

    // The entry of a component that the pointer drags or the focus carries, which stays faint in the place it leaves, or nothing.
    [[nodiscard]] static std::string_view findLeaving(Context& context, const Component& component);

    // Paints the raised surface that an entry in the hand of the pointer lies on, in the drag layer.
    static void paintLifted(Painter& painter, Context& context, const math::Rect2D& bounds, float radius);

    // How much of an entry shows in the place it leaves.
    static constexpr float kLeavingOpacity = 0.35F;

    // Marks the place that takes what is carried or dragged over it.
    static void drawMark(Context& context, const math::Rect2D& bounds, float radius);

    // Draws the picture of a carried item over the focused entry, so the player sees what moves.
    static void drawCarried(Context& context, ItemStack::Id item, const math::Rect2D& bounds);
};

} // namespace haylen::ui
