#include "ui/components/settings/SettingsRow.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/text/Layout.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void SettingsRow::describe(KindBuilder<SettingsRow>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("SettingsRow").parts({"label", "caption"});
    builder.property<&SettingsRow::label>("label", {.invalidation = measured});
    builder.property<&SettingsRow::caption>("caption", {.invalidation = measured});
}

// The label column takes at most half the row, so a row as wide as it measures is at least twice its label column and keeps the label as it measured it, with the control after the gap. The baseline of the row is the first line of its label, centered with the caption in the row.
math::Vec2 SettingsRow::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    const float labelWidth = std::min(context.getMetric(Theme::Metric::SettingsLabelWidth), availableWidth * 0.5F);
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const std::string_view labelText = context.getText(label);
    math::Vec2 textSize = Typography::measureParagraph(context, Theme::Font::Body, labelText, labelWidth);
    if (const std::string_view captionText = context.getText(caption); !captionText.empty()) {
        textSize.y += Typography::measureParagraph(context, Theme::Font::Caption, captionText, labelWidth).y;
    }

    math::Vec2 control;
    if (auto placed = getLayoutChildren(); !placed.empty()) {
        control = placed.front()->measure(layout, Constraints::forWidth(std::max(0.0F, availableWidth - labelWidth - spacing)));
    }

    const float padding = context.getMetric(Theme::Metric::ControlPaddingY);
    const math::Vec2 size{std::max(labelWidth * 2.0F, labelWidth + spacing + control.x), std::max({textSize.y, control.y, context.getMetric(Theme::Metric::ListRowHeight)}) + padding * 2.0F};
    if (!labelText.empty()) {
        const std::shared_ptr<const text::Layout> laid = Typography::layout(context, Theme::Font::Body, labelText, Typography::getStyle(context, Theme::Font::Body, labelWidth));
        if (!laid->lines.empty()) {
            reportBaseline(std::floor((size.y - textSize.y) * 0.5F) + laid->lines.front().baseline);
        }
    }

    return size;
}

void SettingsRow::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    const float padding = context.getMetric(Theme::Metric::ControlPaddingY);
    const math::Rect2D inner = bounds.inset({0.0F, padding, 0.0F, padding});
    const float labelWidth = std::min(context.getMetric(Theme::Metric::SettingsLabelWidth), bounds.width * 0.5F);
    const std::string_view captionText = context.getText(caption);
    labelHeight = Typography::measureParagraph(context, Theme::Font::Body, context.getText(label), labelWidth).y;
    captionHeight = captionText.empty() ? 0.0F : Typography::measureParagraph(context, Theme::Font::Caption, captionText, labelWidth).y;

    // The control stands at the end of the row, which is its left side in a right-to-left UI.
    if (auto placed = getLayoutChildren(); !placed.empty()) {
        Component& control = *placed.front();
        const float available = std::max(0.0F, inner.width - labelWidth - context.getMetric(Theme::Metric::ItemSpacing));
        const math::Vec2 size = control.measure(layout, Constraints::forWidth(available));
        const float width = std::min(control.getAlignment() == Alignment::Stretch ? control.clampWidth(available) : size.x, available);
        control.arrange(layout, context.mirror({inner.getRight() - width, std::floor(inner.getCenter().y - size.y * 0.5F), width, size.y}, inner));
    }
}

// Screen readers read the control of the row by its label, as they read the control of a form field, and the moves of the focus take the control as wide as its row, so no row is passed by for a wider control below it.
void SettingsRow::render(Context& context, const math::Rect2D& bounds) {
    const std::size_t firstTarget = context.getFocus().getTargetCount();
    AccessibilityTree& accessibility = context.getAccessibility();
    const std::string_view outer = accessibility.beginFieldLabel(context.getText(label));
    drawChildren(context);
    accessibility.endFieldLabel(outer);
    context.getFocus().spanSince(firstTarget, bounds);
}

void SettingsRow::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float padding = context.getMetric(Theme::Metric::ControlPaddingY);
    const math::Rect2D inner = bounds.inset({0.0F, padding, 0.0F, padding});
    const float labelWidth = std::min(context.getMetric(Theme::Metric::SettingsLabelWidth), bounds.width * 0.5F);
    const std::string_view captionText = context.getText(caption);
    const float top = std::floor(inner.getCenter().y - (labelHeight + captionHeight) * 0.5F);

    // The label stands at the start of the row and the control at its end, which swap sides in a right-to-left UI.
    Typography::drawParagraph(painter, context, Theme::Font::Body, context.mirror({inner.x, top, labelWidth, labelHeight}, inner), context.getColor(Theme::Color::Text), context.getText(label), Alignment::Start);

    if (!captionText.empty()) {
        Typography::drawParagraph(painter, context, Theme::Font::Caption, context.mirror({inner.x, top + labelHeight, labelWidth, captionHeight}, inner), context.getColor(Theme::Color::TextMuted), captionText, Alignment::Start);
    }
}

} // namespace haylen::ui
