#include "ui/components/choices/Toggle.hpp"

#include <algorithm>
#include <optional>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Paint.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Toggle::describe(KindBuilder<Toggle>& builder) {
    builder.name("Toggle").parts({"track", "knob", "label"}).states({"checked"}).event<Changed>();
    builder.property<&Toggle::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.property<&Toggle::checked>("checked", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
}

math::Vec2 Toggle::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const std::string_view label = context.getText(text);
    const math::Vec2 size = Widgets::measureToggle(context, label, constraints.getAvailableWidth());
    if (const std::optional<float> firstLine = Widgets::getToggleBaseline(context, size, label)) {
        reportBaseline(*firstLine);
    }

    return size;
}

void Toggle::render(Context& context, const math::Rect2D&) {
    const math::Rect2D& box = getBounds();
    const Widgets::Interaction state = Widgets::interact(context, box, box.height * 0.5F);
    if (state.clicked) {
        checked = !checked;
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, Changed{.checked = checked});
    }

    // The knob slides over the frames after a change, and each step records the switch again.
    const float slid = Widgets::slideToggle(context, state.id, checked);
    if (slid != eased) {
        eased = slid;
        invalidateHighlight();
    }

    if (checked) {
        addInteraction(InteractionState::State::Checked);
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }
}

void Toggle::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    Widgets::paintChoiceLabel(painter, context, paintContext.getContent(), context.getMetric(Theme::Metric::ToggleWidth), context.getText(text));
}

// The switch follows the pointer, the presses and the slide of its knob, so it paints as its highlight under the label.
void Toggle::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Widgets::paintToggleMark(painter, paintContext.getContext(), paintContext.getContent(), eased, getInteraction(), getPartStyle("track"), getPartStyle("knob"));
}

// The track mixes the overlay of the pointer and the press over its fill, which the accent of the switched toggle fades into as the knob slides, and the knob darkens while pressed.
void Toggle::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    using State = InteractionState::State;
    Component::writeDefaultStyle(context, style);
    const float height = context.getMetric(Theme::Metric::ToggleHeight);
    const float knob = height - std::min(context.getMetric(Theme::Metric::ToggleKnobInset), height * 0.5F) * 2.0F;
    const Paint track(Theme::Surface::Track);
    const Paint trackFill(Theme::Color::Track);
    const Paint knobSurface(Theme::Surface::Knob);
    const Paint knobFill(Theme::Color::Knob);

    PartStyle& trackPart = style.getPart("track");
    trackPart.getBase().box.background = std::vector<Paint>{trackFill, track};
    trackPart.getBase().box.radius = Corners::all(height * 0.5F);
    trackPart.getBlock(StyleKey::of(State::Hovered)).box.background = std::vector<Paint>{trackFill, Paint(Theme::Color::Hover), track};
    trackPart.getBlock(StyleKey::of(State::Pressed)).box.background = std::vector<Paint>{trackFill, Paint(Theme::Color::Pressed), track};

    PartStyle& knobPart = style.getPart("knob");
    knobPart.getBase().box.background = std::vector<Paint>{knobFill, knobSurface};
    knobPart.getBase().box.radius = Corners::all(knob * 0.5F);
    knobPart.getBlock(StyleKey::of(State::Pressed)).box.background = std::vector<Paint>{knobFill, Paint(Theme::Color::Pressed), knobSurface};
}

bool Toggle::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Switch;
    element.label.assign(context.getText(text));
    element.states = checked ? platform::AccessibilityElement::Checked : 0;
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
