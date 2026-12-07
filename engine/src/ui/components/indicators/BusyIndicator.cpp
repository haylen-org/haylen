#include "ui/components/indicators/BusyIndicator.hpp"

#include <algorithm>

#include "haylen/ui/Context.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void BusyIndicator::readProperties(PropertyReader& reader) {
    reader.read("size", Invalidation::kLayout, size, 4.0F, 1024.0F);
    reader.read("color", Invalidation::kPaint, color);
}

math::Vec2 BusyIndicator::measureContent(Context&, float) {
    return {size, size};
}

void BusyIndicator::render(Context& context, const math::Rect& bounds) {
    addInteraction(InteractionState::State::Loading);
    Widgets::spinner(context, bounds.getCenter(), std::min(bounds.width, bounds.height) * 0.45F, context.getColor(color.value_or(Theme::Color::Accent)));
}

bool BusyIndicator::describe(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::ProgressBar;
    element.states = platform::AccessibilityElement::Busy;
    return true;
}

} // namespace haylen::ui
