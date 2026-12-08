#include "ui/components/containers/FormField.hpp"

#include <string>

#include "haylen/ui/Context.hpp"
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

math::Vec2 FormField::measureContent(Context& context, float availableWidth) {
    math::Vec2 size;
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing) * 0.5F;
    if (!label.isEmpty()) {
        size.y += Typography::getLineHeight(context, Theme::Font::Caption) + spacing;
    }

    if (!getChildren().empty()) {
        const math::Vec2 control = getChildren().front()->measure(context, availableWidth);
        size = {control.x, size.y + control.y};
    }

    if (const std::string_view note = getNoteText(context); !note.empty()) {
        size.y += spacing + Typography::measureParagraph(context, Theme::Font::Caption, note, availableWidth).y;
    }

    return size;
}

void FormField::render(Context& context, const math::Rect& bounds) {
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing) * 0.5F;
    float y = bounds.y;
    if (!label.isEmpty()) {
        std::string& labelText = context.getFrameText();
        labelText.append(context.getText(label));
        if (required) {
            labelText.append(" *");
        }

        Typography::drawAligned(context, Theme::Font::Caption, {bounds.x, y, bounds.width, Typography::getLineHeight(context, Theme::Font::Caption)}, context.getColor(Theme::Color::TextMuted), labelText, Alignment::Start);
        y += Typography::getLineHeight(context, Theme::Font::Caption) + spacing;
    }

    if (!getChildren().empty()) {
        Component& control = *getChildren().front();
        const math::Vec2 size = control.measure(context, bounds.width);
        const float width = control.getAlignment() == Alignment::Stretch ? bounds.width : size.x;
        control.draw(context, {context.alignHorizontally(Alignment::Start, bounds.x, bounds.width, width), y, width, size.y});
        y += size.y + spacing;
    }

    if (const std::string_view note = getNoteText(context); !note.empty()) {
        const math::Vec2 size = Typography::measureParagraph(context, Theme::Font::Caption, note, bounds.width);
        Typography::drawParagraph(context, Theme::Font::Caption, {bounds.x, y, bounds.width, size.y}, context.getColor(error.isEmpty() ? Theme::Color::TextMuted : Theme::Color::DangerText), note, Alignment::Start);
    }
}

std::string_view FormField::getNoteText(Context& context) const {
    return context.getText(error.isEmpty() ? help : error);
}

} // namespace haylen::ui
