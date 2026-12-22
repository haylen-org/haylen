#include "ui/AccessibilityActions.hpp"

#include <optional>

#include "haylen/ui/FocusDirection.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::ui {

bool AccessibilityActions::perform(const platform::Accessibility::Request& request, AccessibilityTree& tree, FocusNavigator& focus, TextSession& text, bool rightToLeft) {
    using Element = platform::AccessibilityElement;
    if (tree.performProvided(request.element, request.action)) {
        return true;
    }

    if (request.action == Element::Activate && tree.press(request.element)) {
        return true;
    }

    const std::optional<ItemStack::Id> target = tree.findTarget(request.element);
    if (!target) {
        return false;
    }

    const FocusDirection increase = rightToLeft ? FocusDirection::Left : FocusDirection::Right;
    const FocusDirection decrease = rightToLeft ? FocusDirection::Right : FocusDirection::Left;
    switch (request.action) {
    case Element::Focus:
        static_cast<void>(focus.focusTarget(*target));
        break;
    case Element::Activate:
        static_cast<void>(focus.pressTarget(*target));
        break;
    case Element::Increment:
        static_cast<void>(focus.stepTarget(*target, increase));
        break;
    case Element::Decrement:
        static_cast<void>(focus.stepTarget(*target, decrease));
        break;
    case Element::SetSelection:
        text.requestSelection(*target, request.selectionStart, request.selectionEnd);
        break;
    case Element::ReplaceText:
        text.requestReplacement({.field = *target, .start = request.selectionStart, .end = request.selectionEnd, .text = request.text});
        break;
    }

    return true;
}

} // namespace haylen::ui
