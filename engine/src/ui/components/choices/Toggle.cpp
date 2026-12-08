#include "ui/components/choices/Toggle.hpp"

#include <optional>
#include <string_view>

#include <imgui.h>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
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

void Toggle::render(Context& context, const math::Rect& bounds) {
    const Widgets::Interaction state = Widgets::interact(context, bounds, bounds.height * 0.5F);
    if (state.clicked) {
        checked = !checked;
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, Changed{.checked = checked});
    }

    // The knob slides over the frames after a change, and each step records the switch again.
    const float slid = Widgets::slideToggle(context, ImGui::GetItemID(), checked);
    if (slid != eased) {
        eased = slid;
        invalidateHighlight();
    }

    if (checked) {
        addInteraction(InteractionState::State::Checked);
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context);
    }
}

void Toggle::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    Widgets::paintChoiceLabel(painter, context, paintContext.getBounds(), context.getMetric(Theme::Metric::ToggleWidth), context.getText(text));
}

// The switch follows the pointer, the presses and the slide of its knob, so it paints as its highlight under the label.
void Toggle::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Widgets::paintToggleMark(painter, paintContext.getContext(), paintContext.getBounds(), eased, getInteraction());
}

bool Toggle::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Switch;
    element.label.assign(context.getText(text));
    element.states = checked ? platform::AccessibilityElement::Checked : 0;
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
