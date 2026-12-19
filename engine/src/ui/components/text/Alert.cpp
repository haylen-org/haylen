#include "ui/components/text/Alert.hpp"

#include <algorithm>
#include <string>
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

void Alert::describe(KindBuilder<Alert>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("Alert").parts({"surface", "bar", "title", "message"});
    builder.choice<Widgets::kTones, &Alert::tone>("tone", {.invalidation = Invalidation::kPaint, .flags = {.inspect = true}});
    builder.property<&Alert::title>("title", {.invalidation = measured});
    builder.property<&Alert::message>("message", {.invalidation = measured});
}

// The alert reports the baseline of the first line of its title, or of its message without a title, which draws from the top of its padding.
math::Vec2 Alert::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float padding = context.getMetric(Theme::Metric::ControlPaddingX);
    const float top = context.getMetric(Theme::Metric::ControlPaddingY);
    const float width = std::max(0.0F, constraints.getAvailableWidth() - padding * 2.0F - context.getMetric(Theme::Metric::ToneBarWidth));
    const std::string_view titleText = context.getText(title);
    const std::string_view messageText = context.getText(message);
    math::Vec2 size;
    if (!titleText.empty()) {
        size = Typography::measureParagraph(context, Theme::Font::Button, titleText, width);
        reportBaseline(top + Widgets::getParagraphBaseline(context, Theme::Font::Button, titleText, width));
    } else if (!messageText.empty()) {
        reportBaseline(top + Widgets::getParagraphBaseline(context, Theme::Font::Body, messageText, width));
    }

    if (!messageText.empty()) {
        const math::Vec2 body = Typography::measureParagraph(context, Theme::Font::Body, messageText, width);
        size = {std::max(size.x, body.x), size.y + body.y};
    }

    return {size.x + padding * 2.0F + context.getMetric(Theme::Metric::ToneBarWidth), size.y + top * 2.0F};
}

void Alert::render(Context&, const math::Rect&) {}

void Alert::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& bounds = paintContext.getContent();
    const Widgets::ToneColors colors = Widgets::getToneColors(tone);
    const float radius = context.getMetric(Theme::Metric::ControlRadius);
    Surfaces::fill(painter, bounds, context.getColor(colors.background), radius);
    // The bar of the tone marks the side the UI starts, clipped from the whole shape so it follows its rounded corners.
    const float barWidth = context.getMetric(Theme::Metric::ToneBarWidth);
    const math::Rect bar = context.mirror({bounds.x, bounds.y, barWidth, bounds.height}, bounds);
    painter.pushClip(bar);
    Surfaces::fill(painter, bounds, context.getColor(colors.fill), radius);
    painter.popClip();

    const float padding = context.getMetric(Theme::Metric::ControlPaddingX);
    const math::Rect inner = context.mirror(math::Rect::fromMinMax({bounds.x + barWidth + padding, bounds.y + context.getMetric(Theme::Metric::ControlPaddingY)}, {bounds.getRight() - padding, bounds.getBottom()}), bounds);
    float y = inner.y;
    if (const std::string_view titleText = context.getText(title); !titleText.empty()) {
        const float height = Typography::measureParagraph(context, Theme::Font::Button, titleText, inner.width).y;
        Typography::drawParagraph(painter, context, Theme::Font::Button, {inner.x, y, inner.width, height}, context.getColor(colors.text), titleText, Alignment::Start);
        y += height;
    }

    Typography::drawParagraph(painter, context, Theme::Font::Body, {inner.x, y, inner.width, inner.getBottom() - y}, context.getColor(Theme::Color::Text), context.getText(message), Alignment::Start);
}

bool Alert::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Alert;
    AccessibilityTree::appendParts(element.label, {context.getText(title), context.getText(message)});
    return true;
}

} // namespace haylen::ui
