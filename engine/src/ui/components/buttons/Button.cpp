#include "ui/components/buttons/Button.hpp"

#include "haylen/ui/Context.hpp"

namespace haylen::ui {

void Button::describe(KindBuilder<Button>& builder) {
    builder.name("Button").parts({"icon", "label"}).event<Clicked>();
    describeButton(builder);
    builder.property<&Button::checked>("checked", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}});
}

void Button::render(Context& context, const math::Rect2D&) {
    if (const int clicks = pressButton(context); clicks > 0) {
        context.emit(*this, Clicked{.clicks = clicks});
    }

    if (checked) {
        addInteraction(InteractionState::State::Checked);
    }
}

bool Button::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    static_cast<void>(ButtonBase::describeAccessibility(context, element));

    if (checked) {
        element.states |= platform::AccessibilityElement::Selected;
    }

    return true;
}

} // namespace haylen::ui
