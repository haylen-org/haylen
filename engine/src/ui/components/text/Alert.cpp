#include "ui/components/text/Alert.hpp"

#include <algorithm>
#include <string>

#include "haylen/ui/AccessibilityTree.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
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

math::Vec2 Alert::measureContent(Context& context, float availableWidth) {
    const float padding = context.getMetric(Theme::Metric::ControlPaddingX);
    const float width = std::max(0.0F, availableWidth - padding * 2.0F - context.getMetric(Theme::Metric::ToneBarWidth));
    math::Vec2 size;
    if (const std::string_view titleText = context.getText(title); !titleText.empty()) {
        size = Typography::measureParagraph(context, Theme::Font::Button, titleText, width);
    }

    if (const std::string_view messageText = context.getText(message); !messageText.empty()) {
        const math::Vec2 body = Typography::measureParagraph(context, Theme::Font::Body, messageText, width);
        size = {std::max(size.x, body.x), size.y + body.y};
    }

    return {size.x + padding * 2.0F + context.getMetric(Theme::Metric::ToneBarWidth), size.y + context.getMetric(Theme::Metric::ControlPaddingY) * 2.0F};
}

void Alert::render(Context& context, const math::Rect& bounds) {
    const Widgets::ToneColors colors = Widgets::getToneColors(tone);
    const float radius = context.getMetric(Theme::Metric::ControlRadius);
    Surfaces::fill(context, bounds, context.getColor(colors.background), radius);
    // The bar of the tone marks the side the UI starts, clipped from the whole shape so it follows its rounded corners.
    const float barWidth = context.getMetric(Theme::Metric::ToneBarWidth);
    const math::Rect bar = context.mirror({bounds.x, bounds.y, barWidth, bounds.height}, bounds);
    context.pushClip(bar);
    Surfaces::fill(context, bounds, context.getColor(colors.fill), radius);
    Context::popClip();

    const float padding = context.getMetric(Theme::Metric::ControlPaddingX);
    const math::Rect inner = context.mirror(math::Rect::fromMinMax({bounds.x + barWidth + padding, bounds.y + context.getMetric(Theme::Metric::ControlPaddingY)}, {bounds.getRight() - padding, bounds.getBottom()}), bounds);
    float y = inner.y;
    if (const std::string_view titleText = context.getText(title); !titleText.empty()) {
        const float height = Typography::measureParagraph(context, Theme::Font::Button, titleText, inner.width).y;
        Typography::drawParagraph(context, Theme::Font::Button, {inner.x, y, inner.width, height}, context.getColor(colors.text), titleText, Alignment::Start);
        y += height;
    }

    Typography::drawParagraph(context, Theme::Font::Body, {inner.x, y, inner.width, inner.getBottom() - y}, context.getColor(Theme::Color::Text), context.getText(message), Alignment::Start);
}

bool Alert::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Alert;
    AccessibilityTree::appendParts(element.label, {context.getText(title), context.getText(message)});
    return true;
}

} // namespace haylen::ui
