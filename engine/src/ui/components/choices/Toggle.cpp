#include "ui/components/choices/Toggle.hpp"

#include "haylen/ui/Context.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Toggle::describe(KindBuilder<Toggle>& builder) {
    builder.name("Toggle").parts({"track", "knob", "label"}).states({"checked"}).event<Changed>();
    builder.property<&Toggle::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.property<&Toggle::checked>("checked", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
}

math::Vec2 Toggle::measureContent(Context& context, float availableWidth) {
    return Widgets::measureToggle(context, context.getText(text), availableWidth);
}

void Toggle::render(Context& context, const math::Rect& bounds) {
    if (checked) {
        addInteraction(InteractionState::State::Checked);
    }

    if (Widgets::toggle(context, bounds, checked, context.getText(text))) {
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, Changed{.checked = checked});
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context);
    }
}

bool Toggle::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Switch;
    element.label.assign(context.getText(text));
    element.states = checked ? platform::AccessibilityElement::Checked : 0;
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
