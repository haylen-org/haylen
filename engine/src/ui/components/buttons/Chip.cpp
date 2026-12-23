#include "ui/components/buttons/Chip.hpp"

#include <algorithm>
#include <string_view>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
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

// The chip presses on its whole box, and a removable chip gives the cross the part of the box from the start of its cross to its end edge.
void Chip::render(Context& context, const math::Rect2D& bounds) {
    const math::Rect2D& box = getBounds();
    const float radius = std::min(context.getMetric(Theme::Metric::ChipRadius), box.height * 0.5F);
    const math::Rect2D cross = removable ? getCross(context, bounds) : math::Rect2D{};
    const bool rightToLeft = context.isRightToLeft();
    math::Rect2D body = box;
    if (removable) {
        body = rightToLeft ? math::Rect2D::fromMinMax({cross.getRight(), box.y}, box.getMax()) : math::Rect2D::fromMinMax(box.getMin(), {cross.x, box.getBottom()});
    }

    const Widgets::Interaction state = Widgets::interact(context, body, radius, "##chip");
    chipState = state.state;
    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    removeState.clear();
    if (removable) {
        const math::Rect2D press = rightToLeft ? math::Rect2D::fromMinMax(box.getMin(), {cross.getRight(), box.getBottom()}) : math::Rect2D::fromMinMax({cross.x, box.y}, box.getMax());
        const Widgets::Interaction removal = Widgets::interact(context, press, radius, "##remove");
        removeState = removal.state;
        context.getAccessibility().addPart(context, removal.id, press, platform::AccessibilityElement::Role::Button, context.getText(EngineTexts::Id::Remove), 0);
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
    const math::Rect2D& content = paintContext.getContent();
    const float remove = removable ? getCross(context, content).width : 0.0F;
    const math::Rect2D body = context.mirror({content.x, content.y, content.width - remove, content.height}, content);
    const math::Color ink = context.getColor(selected ? Theme::Color::AccentText : Theme::Color::Text);
    Typography::drawAligned(painter, context, Theme::Font::Caption, body, ink, context.getText(text), Alignment::Center);
}

// The surface follows the pointer over the chip, and the cross of a removable chip the pointer over the cross.
void Chip::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getBounds();
    const float radius = std::min(context.getMetric(Theme::Metric::ChipRadius), bounds.height * 0.5F);
    const Theme::Surface surface = selected ? Theme::Surface::ChipSelected : Theme::Surface::Chip;
    math::Color fill = context.getColor(selected ? Theme::Color::AccentBackground : Theme::Color::Raised);
    if (chipState.has(InteractionState::State::Hovered)) {
        fill = Widgets::mix(fill, context.getColor(Theme::Color::Hover));
    }

    Surfaces::draw(painter, context, surface, bounds, fill, context.getColor(selected ? Theme::Color::Accent : Theme::Color::Border), radius);

    if (removable) {
        const math::Rect2D cross = getCross(context, paintContext.getContent());
        const float remove = cross.width;
        const math::Vec2 center = cross.getCenter() - math::Vec2{context.isRightToLeft() ? -remove * 0.25F : remove * 0.25F, 0.0F};
        const math::Color color = context.getColor(removeState.has(InteractionState::State::Hovered) ? Theme::Color::DangerText : Theme::Color::TextMuted);
        Widgets::cross(painter, center, remove * 0.18F, context.getMetric(Theme::Metric::StrokeWidth), color);
    }
}

math::Rect2D Chip::getCross(const Context& context, const math::Rect2D& content) const {
    const float remove = content.height * 0.6F;
    return context.mirror({content.getRight() - remove, content.y, remove, content.height}, content);
}

bool Chip::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Button;
    element.label.assign(context.getText(text));
    element.states = selected ? platform::AccessibilityElement::Selected : 0;
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
