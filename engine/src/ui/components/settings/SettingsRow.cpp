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
#include "ui/Widgets.hpp"

namespace haylen::ui {

void SettingsRow::describe(KindBuilder<SettingsRow>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("SettingsRow").parts({"label", "caption"});
    builder.property<&SettingsRow::label>("label", {.invalidation = measured});
    builder.property<&SettingsRow::caption>("caption", {.invalidation = measured});
}

// The label column takes at most half the row. A control whose longest value needs more than the rest takes it from the label, down to the label on one line and the longest word of the caption, and lies below the label where that is not enough.
SettingsRow::Split SettingsRow::shareWidth(LayoutContext& layout, float available) {
    Context& context = layout.getContext();
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const float column = std::min(context.getMetric(Theme::Metric::SettingsLabelWidth), available * 0.5F);
    auto placed = getLayoutChildren();
    if (placed.empty()) {
        return {.labelWidth = column};
    }

    const float rest = std::max(0.0F, available - column - spacing);
    static_cast<void>(placed.front()->measure(layout, Constraints::forWidth(rest)));
    const float least = placed.front()->getLeastWidth();
    if (least <= rest) {
        return {.labelWidth = column};
    }

    float needed = Typography::measure(context, Theme::Font::Body, context.getText(label)).x;
    if (const std::string_view captionText = context.getText(caption); !captionText.empty()) {
        needed = std::max(needed, std::ceil(Typography::layout(context, Theme::Font::Caption, captionText, Typography::getStyle(context, Theme::Font::Caption, column))->minimumWidth));
    }

    const float left = std::floor(available - spacing - least);
    return left >= needed ? Split{.labelWidth = left, .tight = true} : Split{.labelWidth = layout.getDrawnWidth(available, getStylePadding().getHorizontal()), .stacked = true};
}

// The heights of the label and of the caption at a width.
math::Vec2 SettingsRow::measureText(Context& context, float width) const {
    const std::string_view captionText = context.getText(caption);
    const float captioned = captionText.empty() ? 0.0F : Typography::measureParagraph(context, Theme::Font::Caption, captionText, width).y;
    return {Typography::measureParagraph(context, Theme::Font::Body, context.getText(label), width).y, captioned};
}

// A row as wide as it measures is at least twice its label column and keeps the label as it measured it, with the control after the gap, while a row that had to share its width another way takes all of it. The baseline of the row is the first line of its label.
math::Vec2 SettingsRow::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    const auto [labelWidth, tight, stacked] = shareWidth(layout, availableWidth);
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const math::Vec2 heights = measureText(context, labelWidth);
    const float textHeight = heights.x + heights.y;

    math::Vec2 control;
    if (auto placed = getLayoutChildren(); !placed.empty()) {
        control = placed.front()->measure(layout, Constraints::forWidth(stacked ? availableWidth : std::max(0.0F, availableWidth - labelWidth - spacing)));
    }

    const float content = stacked ? textHeight + context.getMetric(Theme::Metric::ContentSpacing) + control.y : std::max(textHeight, control.y);
    const float padding = context.getMetric(Theme::Metric::ControlPaddingY);
    const float width = tight || stacked ? availableWidth : std::max(labelWidth * 2.0F, labelWidth + spacing + control.x);
    const math::Vec2 size{width, std::max(content, context.getMetric(Theme::Metric::ListRowHeight)) + padding * 2.0F};
    if (const std::string_view labelText = context.getText(label); !labelText.empty()) {
        const std::shared_ptr<const text::Layout> laid = Typography::layout(context, Theme::Font::Body, labelText, Typography::getStyle(context, Theme::Font::Body, labelWidth));
        if (!laid->lines.empty()) {
            const float top = stacked ? padding : Widgets::centerAcross(context, {0.0F, 0.0F, size.x, size.y}, textHeight);
            reportBaseline(top + laid->lines.front().baseline);
        }
    }

    return size;
}

void SettingsRow::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    const float padding = context.getMetric(Theme::Metric::ControlPaddingY);
    const math::Rect2D inner = bounds.inset({0.0F, padding, 0.0F, padding});
    split = shareWidth(layout, bounds.width);
    const math::Vec2 heights = measureText(context, split.labelWidth);
    labelHeight = heights.x;
    captionHeight = heights.y;

    // The control stands at the end of the row, which is its left side in a right-to-left UI, or below the label at its start.
    if (auto placed = getLayoutChildren(); !placed.empty()) {
        Component& control = *placed.front();
        const float available = split.stacked ? inner.width : std::max(0.0F, inner.width - split.labelWidth - context.getMetric(Theme::Metric::ItemSpacing));
        const math::Vec2 size = control.measure(layout, Constraints::forWidth(available));
        const float width = std::min(control.getAlignment() == Alignment::Stretch ? control.clampWidth(available) : size.x, available);
        if (split.stacked) {
            const float top = inner.y + labelHeight + captionHeight + context.getMetric(Theme::Metric::ContentSpacing);
            control.arrange(layout, context.mirror({inner.x, top, width, size.y}, inner));
            return;
        }

        control.arrange(layout, context.mirror({inner.getRight() - width, layout.alignY(Alignment::Center, inner.y, inner.height, size.y), width, size.y}, inner));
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
    const float labelWidth = split.labelWidth;
    const std::string_view captionText = context.getText(caption);
    const float top = split.stacked ? inner.y : Widgets::centerAcross(context, inner, labelHeight + captionHeight);

    // The label stands at the start of the row, and the control at its end or below it, which swap sides in a right-to-left UI.
    Typography::drawParagraph(painter, context, Theme::Font::Body, context.mirror({inner.x, top, labelWidth, labelHeight}, inner), context.getColor(Theme::Color::Text), context.getText(label), Alignment::Start);

    if (!captionText.empty()) {
        Typography::drawParagraph(painter, context, Theme::Font::Caption, context.mirror({inner.x, top + labelHeight, labelWidth, captionHeight}, inner), context.getColor(Theme::Color::TextMuted), captionText, Alignment::Start);
    }
}

} // namespace haylen::ui
