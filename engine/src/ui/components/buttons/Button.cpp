#include "ui/components/buttons/Button.hpp"

#include "haylen/ui/Context.hpp"

namespace haylen::ui {

void Button::describe(KindBuilder<Button>& builder) {
    builder.name("Button").parts({"surface", "label", "icon"}).event<Clicked>();
    describeButton(builder);
    builder.property<&Button::checked>("checked", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}});
}

void Button::render(Context& context, const math::Rect& bounds) {
    if (drawButton(context, bounds, checked)) {
        context.emit(*this, Clicked{});
    }
}

bool Button::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    (void)ButtonBase::describeAccessibility(context, element);

    if (checked) {
        element.states |= platform::AccessibilityElement::Selected;
    }

    return true;
}

} // namespace haylen::ui
