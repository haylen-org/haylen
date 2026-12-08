#include "ui/components/indicators/StatusIndicator.hpp"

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

void StatusIndicator::describe(KindBuilder<StatusIndicator>& builder) {
    builder.name("StatusIndicator").parts({"dot", "label"});
    builder.property<&StatusIndicator::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.choice<Widgets::kTones, &StatusIndicator::tone>("tone", {.invalidation = Invalidation::kPaint, .flags = {.inspect = true}});
}

// The text draws on one line centered across the height of the indicator.
math::Vec2 StatusIndicator::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    const std::string_view label = context.getText(text);
    const math::Vec2 textSize = Typography::measure(context, Theme::Font::Caption, label);
    const float dot = getDotSize(context);
    const float height = std::max(dot, textSize.y);
    if (!label.empty()) {
        reportBaseline(Widgets::getAlignedBaseline(context, Theme::Font::Caption, height));
    }

    return {dot + (textSize.x > 0.0F ? dot + textSize.x : 0.0F), height};
}

void StatusIndicator::render(Context&, const math::Rect&) {}

void StatusIndicator::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& bounds = paintContext.getContent();
    const float dot = getDotSize(context);
    const math::Rect marker = context.mirror({bounds.x, bounds.getCenter().y - dot * 0.5F, dot, dot}, bounds);
    Surfaces::fill(painter, marker, context.getColor(Widgets::getToneColors(tone).fill), dot * 0.5F);
    Typography::drawAligned(painter, context, Theme::Font::Caption, context.mirror({bounds.x + dot * 2.0F, bounds.y, bounds.width - dot * 2.0F, bounds.height}, bounds), context.getColor(Theme::Color::TextMuted), context.getText(text), Alignment::Start);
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
