#include "ui/components/indicators/Badge.hpp"

#include <algorithm>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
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
math::Vec2 Badge::measureContent(Context& context, float) {
    const math::Vec2 textSize = Typography::measure(context, Theme::Font::Caption, context.getText(text));
    const math::Insets image = Surfaces::getPadding(context, Theme::Surface::Badge);
    const float height = textSize.y + context.getMetric(Theme::Metric::BadgePaddingY) * 2.0F + image.getVertical();
    return {std::max(height, textSize.x + context.getMetric(Theme::Metric::BadgePaddingX) * 2.0F + image.getHorizontal()), height};
}

void Badge::render(Context& context, const math::Rect& bounds) {
    const Widgets::ToneColors colors = Widgets::getToneColors(tone);
    Surfaces::draw(context, Theme::Surface::Badge, bounds, context.getColor(solid ? colors.fill : colors.background), std::nullopt, bounds.height * 0.5F);
    Typography::drawAligned(context, Theme::Font::Caption, bounds.inset(Surfaces::getPadding(context, Theme::Surface::Badge)), context.getColor(solid ? colors.ink : colors.text), context.getText(text), Alignment::Center);
}

bool Badge::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Text;
    element.label.assign(context.getText(text));
    return !element.label.empty();
}

} // namespace haylen::ui
