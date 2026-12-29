#include "ui/components/overlays/ContextMenu.hpp"

#include <cstddef>
#include <stdexcept>
#include <string>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/OverlayCollector.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "ui/components/PopupList.hpp"

namespace haylen::ui {

void ContextMenu::describe(KindBuilder<ContextMenu>& builder) {
    builder.name("ContextMenu").parts({"popup", "item"}).states({"open"}).event<Selected>().event<Opened>().event<Closed>();
    builder.custom<&ContextMenu::readItems, &ContextMenu::writeItems>("items", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
}

void ContextMenu::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    ChoiceItem::readList(reader, name, what, items);
}

core::Json ContextMenu::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

// The menu takes the size and the baseline of its child, which fills it.
math::Vec2 ContextMenu::measureContent(LayoutContext& layout, const Constraints& constraints) {
    auto visible = getLayoutChildren();
    if (visible.empty()) {
        return {};
    }

    Component& child = *visible.front();
    const math::Vec2 size = child.measure(layout, Constraints::forWidth(constraints.getAvailableWidth()));
    if (child.getBaseline()) {
        reportBaseline(*child.getBaseline());
    }

    return size;
}

void ContextMenu::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    if (auto visible = getLayoutChildren(); !visible.empty()) {
        visible.front()->arrange(layout, bounds);
    }
}

void ContextMenu::command(Context& context, std::string_view name, const core::Json& arguments) {
    if (name != "open") {
        Component::command(context, name, arguments);
        return;
    }

    if (!arguments.is_null() && !(arguments.is_object() && arguments.empty())) {
        throw std::invalid_argument("The \"open\" command takes no arguments.");
    }

    openRequested = true;
}

void ContextMenu::render(Context& context, const math::Rect2D&) {
    const OverlayCollector& overlays = context.getFocus().getOverlays();
    const std::size_t open = overlays.getEntries().size();
    drawChildren(context);

    // A menu inside this one that the same press opened keeps it.
    const bool taken = overlays.getEntries().size() > open;
    if (const std::optional<math::Vec2> opening = findOpening(context, getBounds(), taken)) {
        popup.open(context);
        openedAt = *opening;
    }

    if (const std::optional<std::string> picked = PopupList::draw(context, popup, items, {}, {openedAt.x, openedAt.y, 0.0F, 0.0F}, 0.0F)) {
        context.playSound(Theme::Sound::Press);
        context.emit(*this, Selected{.item = *picked});
    }
}

// Returns where the menu opens this frame: at the pointer for a right click or a long press, below the focused control for `uiMenu`, and below the child for the `open` command. The menu hangs from that point toward the end of the UI.
std::optional<math::Vec2> ContextMenu::findOpening(Context& context, const math::Rect2D& bounds, bool taken) {
    const PointerFrame& frame = context.getBackend().getPointer();
    const math::Vec2 pointer = frame.getLastPosition();
    const bool over = getPointerState().isOver() && frame.getPosition() && bounds.contains(pointer);

    if (std::exchange(openRequested, false)) {
        return math::Vec2{context.isRightToLeft() ? bounds.getRight() : bounds.x, bounds.getBottom()};
    }

    if (taken) {
        return std::nullopt;
    }

    if (over && frame.hasLifted(input::MouseButton::Right)) {
        return pointer;
    }

    // A finger held still wins its long press over the control under it, which then never takes the press as a tap, and opens the menu where it lies.
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (press && press->rested && press->device != PointerEvent::Device::Mouse) {
        return press->position;
    }

    // Accept held on the content, where the menu itself listens to long presses.
    if (const std::optional<math::Rect2D> held = findHeldControl(context)) {
        return math::Vec2{context.isRightToLeft() ? held->getRight() : held->x, held->getBottom()};
    }

    if (context.getFocus().isMenuPressed()) {
        if (const std::optional<math::Rect2D> focused = context.getFocus().findFocusIn(bounds)) {
            return math::Vec2{context.isRightToLeft() ? focused->getRight() : focused->x, focused->getBottom()};
        }
    }

    return std::nullopt;
}

void ContextMenu::drawingStopped(Context&) {
    openRequested = false;
}

GestureInterest ContextMenu::getGestureInterest(const PointerEvent& down) const {
    return {.longPress = down.isOnScreen()};
}

void ContextMenu::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    Component::writeDefaultStyle(context, style);
    Popup::writeDefaultStyle(context, style);
}

} // namespace haylen::ui
