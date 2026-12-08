#include "ui/components/inputs/Slider.hpp"

#include <algorithm>
#include <optional>

#include "haylen/ui/AccessibilityTree.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Slider::describe(KindBuilder<Slider>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("Slider").parts({"track", "fill", "knob"}).event<Changed>();
    builder.property<&Slider::value>("value", {.invalidation = measured, .flags = animated, .player = true});
    builder.property<&Slider::minimum>("min", {.invalidation = measured, .minimum = -Widgets::kSliderLimit, .maximum = Widgets::kSliderLimit, .flags = animated});
    builder.property<&Slider::maximum>("max", {.invalidation = measured, .minimum = -Widgets::kSliderLimit, .maximum = Widgets::kSliderLimit, .flags = animated});
    builder.property<&Slider::step>("step", {.invalidation = measured, .minimum = 0.0, .flags = animated});
    builder.property<&Slider::showValue>("showValue", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.property<&Slider::decimals>("decimals", {.invalidation = measured, .minimum = 0, .maximum = Typography::kMaxDecimals, .flags = {.inspect = true}});
}

void Slider::completeProperties(const PropertyReader& reader) {
    if (minimum >= maximum) {
        reader.fail("min", "must be smaller than \"max\"");
    }

    value = std::clamp(value, minimum, maximum);
}

math::Vec2 Slider::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    return {std::min(constraints.getAvailableWidth(), 360.0F), context.getMetric(Theme::Metric::ControlHeight)};
}

// The shown value takes the room of the wider end of the track, so the track keeps its length while the value changes, and at least the value width of the theme, so the tracks of the sliders of a column line up whatever their ends.
void Slider::render(Context& context, const math::Rect& bounds) {
    float label = 0.0F;
    if (showValue) {
        std::string& lowest = context.getFrameText();
        Typography::appendNumber(lowest, minimum, decimals);
        std::string& highest = context.getFrameText();
        Typography::appendNumber(highest, maximum, decimals);

        const float widest = std::max(Typography::measure(context, Theme::Font::Body, lowest).x, Typography::measure(context, Theme::Font::Body, highest).x);
        label = std::max(widest, context.getMetric(Theme::Metric::SliderValueWidth)) + context.getMetric(Theme::Metric::ItemSpacing);
    }

    const math::Rect track = context.mirror({bounds.x, bounds.y, std::max(0.0F, bounds.width - label), bounds.height}, bounds);
    bool changed = Widgets::slider(context, track, value, minimum, maximum, step);
    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        const double amount = step > 0.0 ? step : (maximum - minimum) / kFocusSteps;
        const double moved = Widgets::snap(value + amount * Widgets::getStep(context, *direction), minimum, maximum, step);
        changed = changed || moved != value;
        value = moved;
    }

    if (changed) {
        context.playSound(Theme::Sound::Step);
        context.emit(*this, Changed{.value = value});
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context);
    }

    if (showValue) {
        std::string& shown = context.getFrameText();
        Typography::appendNumber(shown, value, decimals);
        Typography::drawAligned(context, Theme::Font::Body, context.mirror({bounds.getRight() - label, bounds.y, label, bounds.height}, bounds), context.getColor(Theme::Color::TextMuted), shown, Alignment::End);
    }
}

bool Slider::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Slider;
    Typography::appendNumber(element.value, value, decimals);
    element.actions = platform::AccessibilityElement::Increment | platform::AccessibilityElement::Decrement;
    return true;
}

} // namespace haylen::ui
