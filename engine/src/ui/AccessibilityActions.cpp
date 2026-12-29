#include "ui/AccessibilityActions.hpp"

#include <optional>

#include "haylen/ui/FocusDirection.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/input/ActionEvent.hpp"
#include "haylen/ui/input/InputRouter.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::ui {

bool AccessibilityActions::isPress(platform::AccessibilityElement::Action action) noexcept {
    using Element = platform::AccessibilityElement;
    return action == Element::Activate || action == Element::Increment || action == Element::Decrement || action == Element::LongPress;
}

bool AccessibilityActions::perform(const platform::Accessibility::Request& request, const Place& place) {
    using Element = platform::AccessibilityElement;
    // The areas around an element bring it into view, whoever describes the element.
    if (request.action == Element::ScrollIntoView) {
        return place.tree.reveal(request.element);
    }

    if (place.tree.performProvided(request.element, request.action)) {
        return true;
    }

    if (request.action == Element::Activate && place.tree.press(request.element)) {
        return true;
    }

    if (request.action == Element::ScrollForward || request.action == Element::ScrollBackward) {
        return place.tree.scroll(request.element, request.action == Element::ScrollForward ? 1 : -1);
    }

    const std::optional<ItemStack::Id> target = place.tree.findTarget(request.element);
    if (!target) {
        return false;
    }

    if (request.action == Element::SetSelection) {
        place.text.requestSelection(*target, request.selectionStart, request.selectionEnd);
        return true;
    }

    if (request.action == Element::ReplaceText) {
        place.text.requestReplacement({.field = *target, .start = request.selectionStart, .end = request.selectionEnd, .text = request.text});
        return true;
    }

    // Accept and the directions on a play area belong to the game, which reads them from the action map.
    const bool focused = place.focus.focusTarget(*target);
    if (!focused || !isPress(request.action) || place.focus.getOwner() == FocusNavigator::Owner::PlayArea) {
        return true;
    }

    if (request.action == Element::Activate) {
        if (!send(NavigationInput::Action::Accept, place)) {
            place.focus.pressTarget(*target);
        }

        return true;
    }

    // A long press goes where the menu key goes, besides a node that takes the key itself.
    if (request.action == Element::LongPress) {
        if (!send(NavigationInput::Action::Menu, place)) {
            place.focus.longPressTarget(*target);
        }

        return true;
    }

    const bool right = (request.action == Element::Increment) != place.rightToLeft;
    if (!send(right ? NavigationInput::Action::Right : NavigationInput::Action::Left, place)) {
        place.focus.stepTarget(*target, right ? FocusDirection::Right : FocusDirection::Left);
    }

    return true;
}

bool AccessibilityActions::send(NavigationInput::Action action, const Place& place) {
    if (place.router.isActionDown(action)) {
        return true;
    }

    static_cast<void>(place.router.handle(ActionEvent{.action = action, .down = true}));
    const bool taken = place.layer.isActionTaken(action, place.router);
    static_cast<void>(place.router.handle(ActionEvent{.action = action, .down = false}));
    return taken;
}

} // namespace haylen::ui
