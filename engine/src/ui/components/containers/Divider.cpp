#include "ui/components/containers/Divider.hpp"

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Divider::describe(KindBuilder<Divider>& builder) {
    builder.name("Divider").parts({"line"});
    builder.property<&Divider::vertical>("vertical", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.property<&Divider::color>("color", {.invalidation = Invalidation::kPaint, .flags = {.inspect = true}});
}

math::Vec2 Divider::measureContent(LayoutContext& layout, const Constraints&) {
    const float thickness = layout.getContext().getMetric(Theme::Metric::BorderWidth);
    return {thickness, thickness};
}

void Divider::render(Context&, const math::Rect2D&) {}

// The line runs through the middle of the bounds across the axis it divides, inside them.
void Divider::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float thickness = context.getMetric(Theme::Metric::BorderWidth);
    const math::Vec2 start = bounds.getCenter() - math::Vec2{thickness * 0.5F, thickness * 0.5F};
    const math::Vec2 from = vertical ? math::Vec2{start.x, bounds.y} : math::Vec2{bounds.x, start.y};
    const math::Vec2 to = vertical ? math::Vec2{start.x, bounds.getBottom()} : math::Vec2{bounds.getRight(), start.y};
    Widgets::line(painter, from, to, thickness, context.getColor(color.value_or(Theme::Color::Border)));
}

} // namespace haylen::ui
