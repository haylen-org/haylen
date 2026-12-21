#include "ui/components/inputs/FilterField.hpp"

#include "haylen/ui/Context.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void FilterField::describe(KindBuilder<FilterField>& builder) {
    builder.name("FilterField").parts({"surface", "text", "placeholder", "icon", "clear"}).event<TextEntry::Changed>().event<TextEntry::Submitted>();
    describeTextEntry(builder);
}

void FilterField::render(Context& context, const math::Rect2D& bounds) {
    const float icon = getIconSize(bounds);
    drawEntry(context, icon, value.empty() ? 0.0F : icon);
    if (value.empty()) {
        clearState.clear();
        return;
    }

    const math::Rect2D clear = context.mirror({bounds.getRight() - icon, bounds.y, icon, bounds.height}, bounds);
    const Widgets::Interaction state = Widgets::interact(context, clear, context.getMetric(Theme::Metric::ControlRadius), "##clear");
    clearState = state.state;

    if (state.clicked) {
        value.clear();
        context.playSound(Theme::Sound::Press);
        context.emit(*this, Changed{.value = value});
    }
}

// The magnifying glass is a ring whose stroke runs along the radius of the lens, and a handle out of its lower right side.
void FilterField::paint(PaintContext& paintContext, Painter& painter) {
    TextEntry::paint(paintContext, painter);

    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float icon = getIconSize(bounds);
    const math::Color muted = context.getColor(Theme::Color::TextMuted);
    const math::Vec2 lens = context.mirror({bounds.x + icon * 0.65F, bounds.getCenter().y - icon * 0.08F, 0.0F, 0.0F}, bounds).getMin();
    const float radius = icon * 0.22F;
    const float stroke = context.getMetric(Theme::Metric::StrokeWidth);
    const float outer = radius + stroke * 0.5F;
    painter.drawShape({.bounds = math::Rect2D::fromCenter(lens, {outer * 2.0F, outer * 2.0F}), .radii = {outer, outer, outer, outer}, .color = math::Color::transparent(), .borderWidth = stroke, .borderColor = muted});
    Widgets::line(painter, lens + math::Vec2{radius * 0.7F, radius * 0.7F}, lens + math::Vec2{radius * 1.6F, radius * 1.6F}, stroke, muted);
}

// The clear button lights under the pointer, so it paints as the highlight, which the field places over its text.
void FilterField::paintHighlight(PaintContext& paintContext, Painter& painter) {
    if (value.empty()) {
        return;
    }

    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float icon = getIconSize(bounds);
    const math::Rect2D clear = context.mirror({bounds.getRight() - icon, bounds.y, icon, bounds.height}, bounds);
    const math::Vec2 center = clear.getCenter() - math::Vec2{context.isRightToLeft() ? -icon * 0.2F : icon * 0.2F, 0.0F};
    const bool hovering = clearState.has(InteractionState::State::Hovered);
    Widgets::cross(painter, center, icon * 0.15F, context.getMetric(Theme::Metric::StrokeWidth), context.getColor(hovering ? Theme::Color::Text : Theme::Color::TextMuted));
}

} // namespace haylen::ui
