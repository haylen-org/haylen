#include "ui/components/choices/Checkbox.hpp"

#include "haylen/ui/Context.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Checkbox::readProperties(PropertyReader& reader) {
    reader.read("text", Invalidation::kLayout | Invalidation::kAccessibility, text);
    reader.read("checked", Invalidation::kPaint | Invalidation::kAccessibility, checked);
}

math::Vec2 Checkbox::measureContent(Context& context, float availableWidth) {
    return Widgets::measureChoice(context, context.getText(text), availableWidth);
}

void Checkbox::render(Context& context, const math::Rect& bounds) {
    if (checked) {
        addInteraction(InteractionState::State::Checked);
    }

    if (Widgets::checkbox(context, bounds, checked, context.getText(text))) {
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, "change", {{"checked", checked}});
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context);
    }
}

bool Checkbox::describe(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::CheckBox;
    element.label.assign(context.getText(text));
    element.states = checked ? platform::AccessibilityElement::Checked : 0;
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
