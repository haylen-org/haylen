#include "ui/components/indicators/BusyIndicator.hpp"

#include <algorithm>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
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

// The spinner turns with the time, so it paints as the highlight again every frame it shows and keeps the frames coming.
void BusyIndicator::render(Context& context, const math::Rect2D&) {
    addInteraction(InteractionState::State::Loading);
    invalidateHighlight();
    context.requestFrame();
}

void BusyIndicator::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    Widgets::paintSpinner(painter, context, bounds.getCenter(), std::min(bounds.width, bounds.height) * 0.45F, context.getColor(color.value_or(Theme::Color::Accent)));
}

bool BusyIndicator::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::ProgressBar;
    element.states = platform::AccessibilityElement::Busy;
    return true;
}

} // namespace haylen::ui
