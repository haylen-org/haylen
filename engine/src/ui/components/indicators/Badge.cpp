#include "ui/components/indicators/Badge.hpp"

#include <algorithm>
#include <string_view>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Badge::describe(KindBuilder<Badge>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("Badge").parts({"surface", "label"});
    builder.property<&Badge::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.choice<Widgets::kTones, &Badge::tone>("tone", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&Badge::solid>("solid", {.invalidation = Invalidation::kPaint, .flags = inspected});
}

// A badge is never narrower than it is tall, so a short count sits in a circle.
// The text draws on one line centered inside the padding of the image of the badge.
math::Vec2 Badge::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    const std::string_view label = context.getText(text);
    const math::Vec2 textSize = Typography::measure(context, Theme::Font::Caption, label);
    const math::Insets image = Surfaces::getPadding(context, Theme::Surface::Badge);
    const float height = textSize.y + context.getMetric(Theme::Metric::BadgePaddingY) * 2.0F + image.getVertical();
    if (!label.empty()) {
        reportBaseline(image.top + Widgets::getAlignedBaseline(context, Theme::Font::Caption, height - image.getVertical()));
    }

    return {std::max(height, textSize.x + context.getMetric(Theme::Metric::BadgePaddingX) * 2.0F + image.getHorizontal()), height};
}

void Badge::render(Context&, const math::Rect&) {}

void Badge::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& bounds = paintContext.getContent();
    const Widgets::ToneColors colors = Widgets::getToneColors(tone);
    Surfaces::draw(painter, context, Theme::Surface::Badge, bounds, context.getColor(solid ? colors.fill : colors.background), std::nullopt, bounds.height * 0.5F);
    Typography::drawAligned(painter, context, Theme::Font::Caption, bounds.inset(Surfaces::getPadding(context, Theme::Surface::Badge)), context.getColor(solid ? colors.ink : colors.text), context.getText(text), Alignment::Center);
}

bool Badge::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Text;
    element.label.assign(context.getText(text));
    return !element.label.empty();
}

} // namespace haylen::ui
