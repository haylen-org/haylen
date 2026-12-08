#include "ui/components/buttons/Chip.hpp"

#include <algorithm>
#include <string_view>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Chip::describe(KindBuilder<Chip>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("Chip").parts({"surface", "label", "remove"}).states({"selected"}).event<Changed>().event<Removed>();
    builder.property<&Chip::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.property<&Chip::selected>("selected", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = inspected, .player = true});
    builder.property<&Chip::removable>("removable", {.invalidation = Invalidation::kLayout, .flags = inspected});
}

// The label draws on one line centered across the height of the chip.
math::Vec2 Chip::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    const std::string_view label = context.getText(text);
    const float height = context.getMetric(Theme::Metric::ChipHeight);
    const float padding = context.getMetric(Theme::Metric::ControlPaddingX) * 0.75F;
    const float remove = removable ? height * 0.6F : 0.0F;
    if (!label.empty()) {
        reportBaseline(Widgets::getAlignedBaseline(context, Theme::Font::Caption, height));
    }

    return {Typography::measure(context, Theme::Font::Caption, label).x + padding * 2.0F + remove, height};
}

void Chip::render(Context& context, const math::Rect& bounds) {
    const float remove = removable ? bounds.height * 0.6F : 0.0F;
    const math::Rect body = context.mirror({bounds.x, bounds.y, bounds.width - remove, bounds.height}, bounds);
    const float radius = std::min(context.getMetric(Theme::Metric::ChipRadius), bounds.height * 0.5F);
    const Widgets::Interaction state = Widgets::interact(context, body, radius, "##chip");
    chipState = state.state;
    if (takeFocusRequest()) {
        Widgets::focusItem(context);
    }

    removeState.clear();
    if (removable) {
        const math::Rect cross = context.mirror({bounds.getRight() - remove, bounds.y, remove, bounds.height}, bounds);
        const Widgets::Interaction removal = Widgets::interact(context, cross, radius, "##remove");
        removeState = removal.state;
        if (removal.clicked) {
            context.emit(*this, Removed{});
        }
    }

    if (state.clicked) {
        selected = !selected;
        invalidatePaint();
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, Changed{.selected = selected});
    }
}

void Chip::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& bounds = paintContext.getBounds();
    const float remove = removable ? bounds.height * 0.6F : 0.0F;
    const math::Rect body = context.mirror({bounds.x, bounds.y, bounds.width - remove, bounds.height}, bounds);
    const math::Color ink = context.getColor(selected ? Theme::Color::AccentText : Theme::Color::Text);
    Typography::drawAligned(painter, context, Theme::Font::Caption, body, ink, context.getText(text), Alignment::Center);
}

// The surface follows the pointer over the chip, and the cross of a removable chip the pointer over the cross.
void Chip::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& bounds = paintContext.getBounds();
    const float radius = std::min(context.getMetric(Theme::Metric::ChipRadius), bounds.height * 0.5F);
    const Theme::Surface surface = selected ? Theme::Surface::ChipSelected : Theme::Surface::Chip;
    math::Color fill = context.getColor(selected ? Theme::Color::AccentBackground : Theme::Color::Raised);
    if (chipState.has(InteractionState::State::Hovered)) {
        fill = Widgets::mix(fill, context.getColor(Theme::Color::Hover));
    }

    Surfaces::draw(painter, context, surface, bounds, fill, context.getColor(selected ? Theme::Color::Accent : Theme::Color::Border), radius);

    if (removable) {
        const float remove = bounds.height * 0.6F;
        const math::Rect cross = context.mirror({bounds.getRight() - remove, bounds.y, remove, bounds.height}, bounds);
        const math::Vec2 center = cross.getCenter() - math::Vec2{context.isRightToLeft() ? -remove * 0.25F : remove * 0.25F, 0.0F};
        const math::Color color = context.getColor(removeState.has(InteractionState::State::Hovered) ? Theme::Color::DangerText : Theme::Color::TextMuted);
        Widgets::cross(painter, center, remove * 0.18F, context.getMetric(Theme::Metric::StrokeWidth), color);
    }
}

bool Chip::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Button;
    element.label.assign(context.getText(text));
    element.states = selected ? platform::AccessibilityElement::Selected : 0;
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
