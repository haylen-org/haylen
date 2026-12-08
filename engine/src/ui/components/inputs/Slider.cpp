#include "ui/components/inputs/Slider.hpp"

#include <algorithm>
#include <optional>

#include "haylen/ui/AccessibilityTree.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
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

void Slider::render(Context& context, const math::Rect& bounds) {
    const Widgets::SliderInteraction sliding = Widgets::slider(context, getTrack(context, bounds), value, minimum, maximum, step);
    bool changed = sliding.changed;
    knobState = sliding.state;

    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        const double amount = step > 0.0 ? step : (maximum - minimum) / kFocusSteps;
        const double moved = Widgets::snap(value + amount * Widgets::getStep(context, *direction), minimum, maximum, step);
        changed = changed || moved != value;
        value = moved;
    }

    // The knob moves in the highlight, and the shown value is part of the paint.
    if (changed) {
        context.playSound(Theme::Sound::Step);
        context.emit(*this, Changed{.value = value});
        if (showValue) {
            invalidatePaint();
        } else {
            invalidateHighlight();
        }
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context);
    }
}

void Slider::paint(PaintContext& paintContext, Painter& painter) {
    if (!showValue) {
        return;
    }

    Context& context = paintContext.getContext();
    const math::Rect& area = paintContext.getBounds();
    const float label = getValueWidth(context);
    std::string& shown = context.getFrameText();
    Typography::appendNumber(shown, value, decimals);
    Typography::drawAligned(painter, context, Theme::Font::Body, context.mirror({area.getRight() - label, area.y, label, area.height}, area), context.getColor(Theme::Color::TextMuted), shown, Alignment::End);
}

void Slider::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    Widgets::paintSlider(painter, context, getTrack(context, paintContext.getBounds()), value, minimum, maximum, knobState);
}

// The shown value takes the room of the wider end of the track, so the track keeps its length while the value changes, and at least the value width of the theme, so the tracks of the sliders of a column line up whatever their ends.
float Slider::getValueWidth(Context& context) const {
    if (!showValue) {
        return 0.0F;
    }

    std::string& lowest = context.getFrameText();
    Typography::appendNumber(lowest, minimum, decimals);
    std::string& highest = context.getFrameText();
    Typography::appendNumber(highest, maximum, decimals);

    const float widest = std::max(Typography::measure(context, Theme::Font::Body, lowest).x, Typography::measure(context, Theme::Font::Body, highest).x);
    return std::max(widest, context.getMetric(Theme::Metric::SliderValueWidth)) + context.getMetric(Theme::Metric::ItemSpacing);
}

math::Rect Slider::getTrack(Context& context, const math::Rect& bounds) const {
    const float label = getValueWidth(context);
    return context.mirror({bounds.x, bounds.y, std::max(0.0F, bounds.width - label), bounds.height}, bounds);
}

bool Slider::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Slider;
    Typography::appendNumber(element.value, value, decimals);
    element.actions = platform::AccessibilityElement::Increment | platform::AccessibilityElement::Decrement;
    return true;
}

} // namespace haylen::ui
