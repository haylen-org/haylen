#include "ui/components/choices/Checkbox.hpp"

#include "haylen/ui/Context.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Checkbox::describe(KindBuilder<Checkbox>& builder) {
    builder.name("Checkbox").parts({"box", "check", "label"}).states({"checked"}).event<Changed>();
    builder.property<&Checkbox::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.property<&Checkbox::checked>("checked", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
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
        context.emit(*this, Changed{.checked = checked});
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context);
    }
}

bool Checkbox::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::CheckBox;
    element.label.assign(context.getText(text));
    element.states = checked ? platform::AccessibilityElement::Checked : 0;
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
