#include "ui/components/indicators/BusyIndicator.hpp"

#include <algorithm>

#include "haylen/ui/Context.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void BusyIndicator::describe(KindBuilder<BusyIndicator>& builder) {
    builder.name("BusyIndicator");
    builder.property<&BusyIndicator::size>("size", {.invalidation = Invalidation::kLayout, .minimum = 4.0, .maximum = 1024.0, .flags = {.inspect = true}});
    builder.property<&BusyIndicator::color>("color", {.invalidation = Invalidation::kPaint, .flags = {.inspect = true}});
}

math::Vec2 BusyIndicator::measureContent(LayoutContext&, const Constraints&) {
    return {size, size};
}

void BusyIndicator::render(Context& context, const math::Rect& bounds) {
    addInteraction(InteractionState::State::Loading);
    Widgets::spinner(context, bounds.getCenter(), std::min(bounds.width, bounds.height) * 0.45F, context.getColor(color.value_or(Theme::Color::Accent)));
}

bool BusyIndicator::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::ProgressBar;
    element.states = platform::AccessibilityElement::Busy;
    return true;
}

} // namespace haylen::ui
