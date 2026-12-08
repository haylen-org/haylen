#include "ui/components/indicators/StatusIndicator.hpp"

#include <algorithm>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void StatusIndicator::describe(KindBuilder<StatusIndicator>& builder) {
    builder.name("StatusIndicator").parts({"dot", "label"});
    builder.property<&StatusIndicator::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.choice<Widgets::kTones, &StatusIndicator::tone>("tone", {.invalidation = Invalidation::kPaint, .flags = {.inspect = true}});
}

math::Vec2 StatusIndicator::measureContent(Context& context, float) {
    const math::Vec2 textSize = Typography::measure(context, Theme::Font::Caption, context.getText(text));
    const float dot = getDotSize(context);
    return {dot + (textSize.x > 0.0F ? dot + textSize.x : 0.0F), std::max(dot, textSize.y)};
}

void StatusIndicator::render(Context& context, const math::Rect& bounds) {
    const float dot = getDotSize(context);
    const math::Rect marker = context.mirror({bounds.x, bounds.getCenter().y - dot * 0.5F, dot, dot}, bounds);
    Surfaces::fill(context, marker, context.getColor(Widgets::getToneColors(tone).fill), dot * 0.5F);
    Typography::drawAligned(context, Theme::Font::Caption, context.mirror({bounds.x + dot * 2.0F, bounds.y, bounds.width - dot * 2.0F, bounds.height}, bounds), context.getColor(Theme::Color::TextMuted), context.getText(text), Alignment::Start);
}

float StatusIndicator::getDotSize(Context& context) {
    return Typography::getLineHeight(context, Theme::Font::Caption) * 0.5F;
}

bool StatusIndicator::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Text;
    element.label.assign(context.getText(text));
    return !element.label.empty();
}

} // namespace haylen::ui
