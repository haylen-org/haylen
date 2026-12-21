#include "ui/components/choices/Checkbox.hpp"

#include <optional>
#include <string_view>
#include <vector>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Paint.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Checkbox::describe(KindBuilder<Checkbox>& builder) {
    builder.name("Checkbox").parts({"box", "mark", "label"}).states({"checked"}).event<Changed>();
    builder.property<&Checkbox::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.property<&Checkbox::checked>("checked", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
}

math::Vec2 Checkbox::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const std::string_view label = context.getText(text);
    const math::Vec2 size = Widgets::measureChoice(context, label, constraints.getAvailableWidth());
    if (const std::optional<float> firstLine = Widgets::getChoiceBaseline(context, size, label)) {
        reportBaseline(*firstLine);
    }

    return size;
}

void Checkbox::render(Context& context, const math::Rect2D&) {
    const Widgets::Interaction state = Widgets::interact(context, getBounds(), context.getMetric(Theme::Metric::ControlRadius));
    if (state.clicked) {
        checked = !checked;
        invalidateHighlight();
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, Changed{.checked = checked});
    }

    if (checked) {
        addInteraction(InteractionState::State::Checked);
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }
}

void Checkbox::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    Widgets::paintChoiceLabel(painter, context, paintContext.getContent(), context.getMetric(Theme::Metric::ChoiceSize), context.getText(text));
}

// The box follows the pointer over the check box, so it paints as its highlight under the label.
void Checkbox::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Widgets::paintCheckMark(painter, paintContext.getContext(), paintContext.getContent(), checked, getPartStyle("box"), getPartStyle("mark"));
}

// The box mixes the hover color of the theme over its fill and fills with the accent once checked, where the mark draws in the color that reads on the accent.
void Checkbox::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    using State = InteractionState::State;
    Component::writeDefaultStyle(context, style);
    const float border = context.getMetric(Theme::Metric::BorderWidth);
    const Paint check(Theme::Surface::Check);
    const Paint checkedSurface(Theme::Surface::CheckChecked);
    const Paint raised(Theme::Color::Raised);
    const Paint accent(Theme::Color::Accent);
    const Paint hover(Theme::Color::Hover);
    const StyleKey checkedState = StyleKey::of(State::Checked);
    const StyleKey hoveredState = StyleKey::of(State::Hovered);

    PartStyle& box = style.getPart("box");
    box.getBase().box.background = std::vector<Paint>{raised, check};
    box.getBase().box.border.setAll({.width = border, .color = Paint(Theme::Color::BorderStrong)});
    box.getBase().box.radius = Corners::all(context.getMetric(Theme::Metric::CheckRadius));
    box.getBlock(hoveredState).box.background = std::vector<Paint>{raised, hover, check};
    box.getBlock(checkedState).box.background = std::vector<Paint>{accent, checkedSurface};
    box.getBlock(checkedState).box.border.setAll({.width = border, .color = accent});
    box.getBlock(checkedState | hoveredState).box.background = std::vector<Paint>{accent, hover, checkedSurface};
    style.getPart("mark").getBase().text.color = Theme::Color::OnAccent;
}

bool Checkbox::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::CheckBox;
    element.label.assign(context.getText(text));
    element.states = checked ? platform::AccessibilityElement::Checked : 0;
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
