#include "ui/components/indicators/Icon.hpp"

#include <algorithm>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::ui {

void Icon::describe(KindBuilder<Icon>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("Icon");
    builder.property<&Icon::image>("image", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = inspected});
    builder.property<&Icon::size>("size", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 1024.0, .flags = {.inspect = true}});
    builder.property<&Icon::color>("color", {.invalidation = Invalidation::kPaint, .flags = inspected});
}

math::Vec2 Icon::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    const float side = size > 0.0F ? size : context.getMetric(Theme::Metric::IconSize);
    return {side, side};
}

void Icon::render(Context&, const math::Rect2D&) {}

void Icon::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float side = std::min(bounds.width, bounds.height);
    const math::Rect2D square{bounds.getCenter().x - side * 0.5F, bounds.getCenter().y - side * 0.5F, side, side};
    painter.drawImage(context.getImage(image, square.getSize()), square, color ? context.getColor(*color) : math::Color::white());
}

// An icon is decorative until the app gives it a label.
bool Icon::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Image;
    return false;
}

} // namespace haylen::ui
