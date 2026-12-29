#include "ui/components/containers/FormField.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/text/Layout.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void FormField::describe(KindBuilder<FormField>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("FormField").parts({"label", "help", "error"});
    builder.property<&FormField::label>("label", {.invalidation = measured});
    builder.property<&FormField::help>("help", {.invalidation = measured});
    builder.property<&FormField::error>("error", {.invalidation = measured});
    builder.property<&FormField::required>("required", {.invalidation = measured, .flags = {.inspect = true}});
}

// The label is one line centered in a line of its font at the top of the field, and its baseline is the baseline of the field, so a row that aligns by baselines lines up the label with the text beside the field. The field is as wide as the widest of its label, its control and its note, so a small control leaves both of them their room.
math::Vec2 FormField::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    math::Vec2 size;
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing) * 0.5F;
    if (!label.isEmpty()) {
        const float lineHeight = Typography::getLineHeight(context, Theme::Font::Caption);
        const std::shared_ptr<const text::Layout> laid = Typography::layout(context, Theme::Font::Caption, context.getText(label), Typography::getStyle(context, Theme::Font::Caption));
        if (!laid->lines.empty()) {
            reportBaseline((lineHeight - laid->size.y) * 0.5F + laid->lines.front().baseline);
        }

        const float labelWidth = Typography::measure(context, Theme::Font::Caption, getLabelText(context)).x;
        size = {std::min(labelWidth, availableWidth), lineHeight + spacing};
    }

    if (!getChildren().empty()) {
        const math::Vec2 control = getChildren().front()->measure(layout, Constraints::forWidth(availableWidth));
        size = {std::max(size.x, control.x), size.y + control.y};
    }

    if (const std::string_view note = getNoteText(context); !note.empty()) {
        const math::Vec2 paragraph = Typography::measureParagraph(context, Theme::Font::Caption, note, layout.getDrawnWidth(availableWidth, getStylePadding().getHorizontal()));
        size = {std::max(size.x, paragraph.x), size.y + spacing + paragraph.y};
    }

    return size;
}

// The control stretches across the field within its size bounds and stands at the start of the field.
void FormField::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing) * 0.5F;
    float y = bounds.y;
    if (!label.isEmpty()) {
        y += Typography::getLineHeight(context, Theme::Font::Caption) + spacing;
    }

    if (!getChildren().empty()) {
        Component& control = *getChildren().front();
        const math::Vec2 size = control.measure(layout, Constraints::forWidth(bounds.width));
        const float width = std::min(control.getAlignment() == Alignment::Stretch ? control.clampWidth(bounds.width) : size.x, bounds.width);
        control.arrange(layout, {context.alignHorizontally(Alignment::Start, bounds.x, bounds.width, width), y, width, size.y});
        y += size.y + spacing;
    }

    const std::string_view note = getNoteText(context);
    noteTop = y - bounds.y;
    noteHeight = note.empty() ? 0.0F : Typography::measureParagraph(context, Theme::Font::Caption, note, layout.getDrawnWidth(bounds.width, getStylePadding().getHorizontal())).y;
}

// Screen readers read the control of the field by the label of the field, as the label names the control for the people who see it.
void FormField::render(Context& context, const math::Rect2D&) {
    AccessibilityTree& accessibility = context.getAccessibility();
    const std::string_view outer = accessibility.beginFieldLabel(context.getText(label));
    drawChildren(context);
    accessibility.endFieldLabel(outer);
}

// The label paints above the control and the note below it, around the place of the children.
void FormField::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    if (!label.isEmpty()) {
        Typography::drawAligned(painter, context, Theme::Font::Caption, {bounds.x, bounds.y, bounds.width, Typography::getLineHeight(context, Theme::Font::Caption)}, context.getColor(Theme::Color::TextMuted), getLabelText(context), Alignment::Start);
    }

    painter.drawChildren();

    if (const std::string_view note = getNoteText(context); !note.empty()) {
        Typography::drawParagraph(painter, context, Theme::Font::Caption, {bounds.x, bounds.y + noteTop, bounds.width, noteHeight}, context.getColor(error.isEmpty() ? Theme::Color::TextMuted : Theme::Color::DangerText), note, Alignment::Start);
    }
}

// The label ends with a mark while the field is required.
std::string_view FormField::getLabelText(Context& context) const {
    const std::string_view shown = context.getText(label);
    if (!required) {
        return shown;
    }

    std::string& marked = context.getFrameText();
    marked.append(shown).append(" *");
    return marked;
}

std::string_view FormField::getNoteText(Context& context) const {
    return context.getText(error.isEmpty() ? help : error);
}

} // namespace haylen::ui
