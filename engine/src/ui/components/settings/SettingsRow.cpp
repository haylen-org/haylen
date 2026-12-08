#include "ui/components/settings/SettingsRow.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "haylen/ui/Context.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void SettingsRow::describe(KindBuilder<SettingsRow>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("SettingsRow").parts({"label", "caption"});
    builder.property<&SettingsRow::label>("label", {.invalidation = measured});
    builder.property<&SettingsRow::caption>("caption", {.invalidation = measured});
}

// The label column takes at most half the row, so a row as wide as it measures is at least twice its label column and keeps the label as it measured it, with the control after the gap.
math::Vec2 SettingsRow::measureContent(Context& context, float availableWidth) {
    const float labelWidth = std::min(context.getMetric(Theme::Metric::SettingsLabelWidth), availableWidth * 0.5F);
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    math::Vec2 text = Typography::measureParagraph(context, Theme::Font::Body, context.getText(label), labelWidth);
    if (const std::string_view captionText = context.getText(caption); !captionText.empty()) {
        text.y += Typography::measureParagraph(context, Theme::Font::Caption, captionText, labelWidth).y;
    }

    math::Vec2 control;
    if (!getChildren().empty()) {
        control = getChildren().front()->measure(context, std::max(0.0F, availableWidth - labelWidth - spacing));
    }

    const float padding = context.getMetric(Theme::Metric::ControlPaddingY);
    return {std::max(labelWidth * 2.0F, labelWidth + spacing + control.x), std::max({text.y, control.y, context.getMetric(Theme::Metric::ListRowHeight)}) + padding * 2.0F};
}

void SettingsRow::render(Context& context, const math::Rect& bounds) {
    const float padding = context.getMetric(Theme::Metric::ControlPaddingY);
    const math::Rect inner = bounds.inset({0.0F, padding, 0.0F, padding});
    const float labelWidth = std::min(context.getMetric(Theme::Metric::SettingsLabelWidth), bounds.width * 0.5F);

    const std::string_view labelText = context.getText(label);
    const std::string_view captionText = context.getText(caption);
    const float labelHeight = Typography::measureParagraph(context, Theme::Font::Body, labelText, labelWidth).y;
    const float captionHeight = captionText.empty() ? 0.0F : Typography::measureParagraph(context, Theme::Font::Caption, captionText, labelWidth).y;
    const float top = std::floor(inner.getCenter().y - (labelHeight + captionHeight) * 0.5F);
    // The label stands at the start of the row and the control at its end, which swap sides in a right-to-left UI.
    Typography::drawParagraph(context, Theme::Font::Body, context.mirror({inner.x, top, labelWidth, labelHeight}, inner), context.getColor(Theme::Color::Text), labelText, Alignment::Start);

    if (!captionText.empty()) {
        Typography::drawParagraph(context, Theme::Font::Caption, context.mirror({inner.x, top + labelHeight, labelWidth, captionHeight}, inner), context.getColor(Theme::Color::TextMuted), captionText, Alignment::Start);
    }

    if (!getChildren().empty() && getChildren().front()->getCommon().visible) {
        Component& control = *getChildren().front();
        const float available = std::max(0.0F, inner.width - labelWidth - context.getMetric(Theme::Metric::ItemSpacing));
        const math::Vec2 size = control.measure(context, available);
        const float width = control.getAlignment() == Alignment::Stretch ? available : std::min(size.x, available);
        control.draw(context, context.mirror({inner.getRight() - width, std::floor(inner.getCenter().y - size.y * 0.5F), width, size.y}, inner));
    }
}

} // namespace haylen::ui
