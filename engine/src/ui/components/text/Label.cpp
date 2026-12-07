#include "ui/components/text/Label.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

#include "haylen/ui/Context.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void Label::readProperties(PropertyReader& reader) {
    reader.read("text", Invalidation::kLayout | Invalidation::kAccessibility, text);
    reader.readChoice<Theme::Font>("font", Invalidation::kLayout, font, Theme::kFontNames);
    reader.read("color", Invalidation::kPaint, color);
    reader.readChoice<Alignment>("textAlign", Invalidation::kPaint, textAlign, Typography::kAlignments);
    reader.read("wrap", Invalidation::kLayout, wrap);
    if (reader.has("outline")) {
        math::Color outlineColor;
        reader.read("outline", Invalidation::kPaint, outlineColor);
        outline = outlineColor;
    }

    reader.read("outlineWidth", Invalidation::kPaint, outlineWidth, 0.0F, 16.0F);
    reader.read("gradient", Invalidation::kPaint, gradient);
    reader.read("minScale", Invalidation::kLayout, minScale, 0.25F, 1.0F);
}

math::Vec2 Label::measureContent(Context& context, float availableWidth) {
    return Typography::measureParagraph(context, font, context.getText(text), wrap ? availableWidth : -1.0F);
}

// Wrapped lines taller than the label draw smaller down to the smallest scale. Without wrapping every line of the text keeps its own line, a text wider than the label draws smaller down to the smallest scale, a line that still does not fit ends with an ellipsis, and the block of lines sits in the middle of the height.
void Label::render(Context& context, const math::Rect& bounds) {
    const std::string_view full = context.getText(text);
    if (wrap) {
        Typography::drawParagraph(context, font, bounds, context.getColor(color.value_or(Theme::Color::Text)), full, textAlign, {.outline = outline, .outlineWidth = outlineWidth, .gradient = gradient}, 1.0F, minScale);
        return;
    }

    std::string_view shown = full;
    const float natural = Typography::measure(context, font, full).x;
    const float scale = natural > bounds.width ? std::max(minScale, bounds.width / natural) : 1.0F;
    const float room = bounds.width / scale;
    if (natural > room) {
        std::string& lines = context.getFrameText();
        std::size_t start = 0;
        while (start <= full.size()) {
            const std::size_t end = std::min(full.find('\n', start), full.size());
            lines += Typography::elide(context, font, full.substr(start, end - start), room);
            if (end < full.size()) {
                lines += '\n';
            }

            start = end + 1;
        }

        shown = lines;
    }

    const float height = Typography::measureParagraph(context, font, shown, -1.0F).y * scale;
    const math::Rect block{bounds.x, std::floor(bounds.y + (bounds.height - height) * 0.5F), bounds.width, height};
    Typography::drawParagraph(context, font, block, context.getColor(color.value_or(Theme::Color::Text)), shown, textAlign, {.outline = outline, .outlineWidth = outlineWidth, .gradient = gradient}, scale);
}

bool Label::describe(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Text;
    element.label.assign(context.getText(text));
    return true;
}

} // namespace haylen::ui
