#include "ui/components/text/Label.hpp"

#include <algorithm>
#include <string>
#include <string_view>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Label::describe(KindBuilder<Label>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("Label");
    builder.property<&Label::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.choice<&Label::font>("font", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Label::color>("color", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.choiceOf<Typography::kAlignments, &Label::textAlign>("textAlign", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&Label::wrap>("wrap", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Label::outline>("outline", {.invalidation = Invalidation::kPaint, .flags = {.inspect = true}});
    builder.property<&Label::outlineWidth>("outlineWidth", {.invalidation = Invalidation::kPaint, .minimum = 0.0, .maximum = 16.0, .flags = animated});
    builder.property<&Label::gradient>("gradient", {.invalidation = Invalidation::kPaint});
    builder.property<&Label::minScale>("minScale", {.invalidation = Invalidation::kLayout, .minimum = 0.25, .maximum = 1.0, .flags = animated});
}

// A label reports the baseline of its first line at full size, where a label that wraps draws its lines from its top and one that does not wrap centers them in its height, which is the height of its lines.
math::Vec2 Label::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const std::string_view shown = context.getText(text);
    const float wrapWidth = wrap ? constraints.getAvailableWidth() : -1.0F;
    reportBaseline(Widgets::getParagraphBaseline(context, font, shown, wrapWidth));
    return Typography::measureParagraph(context, font, shown, wrapWidth);
}

void Label::render(Context&, const math::Rect2D&) {}

// Wrapped lines taller than the label draw smaller down to the smallest scale. Without wrapping every line of the text keeps its own line, a text wider than the label draws smaller down to the smallest scale, a line that still does not fit ends with an ellipsis, and the block of lines sits in the middle of the height.
void Label::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const std::string_view full = context.getText(text);
    if (wrap) {
        Typography::drawParagraph(painter, context, font, bounds, context.getColor(color.value_or(Theme::Color::Text)), full, textAlign, {.outline = outline, .outlineWidth = outlineWidth, .gradient = gradient}, 1.0F, minScale);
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
    const math::Rect2D block{bounds.x, LayoutContext::alignTo(Alignment::Center, bounds.y, bounds.height, height, context.getBackend().getDensity().y), bounds.width, height};
    Typography::drawParagraph(painter, context, font, block, context.getColor(color.value_or(Theme::Color::Text)), shown, textAlign, {.outline = outline, .outlineWidth = outlineWidth, .gradient = gradient}, scale);
}

bool Label::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Text;
    element.label.assign(context.getText(text));
    return true;
}

} // namespace haylen::ui
