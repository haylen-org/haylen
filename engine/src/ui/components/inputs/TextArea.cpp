#include "ui/components/inputs/TextArea.hpp"

#include <algorithm>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void TextArea::describe(KindBuilder<TextArea>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("TextArea").parts({"surface", "text", "placeholder", "scrollbar"}).event<TextEntry::Changed>().event<TextEntry::Submitted>();
    describeTextEntry(builder);
    builder.property<&TextArea::rows>("rows", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .minimum = 1, .maximum = 200, .flags = inspected});
    builder.property<&TextArea::scrolling, &TextEditor::Scrolling::barWanted>("scrollbar", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.choice<&TextArea::scrolling, &TextEditor::Scrolling::physics>("scrollPhysics", {.flags = inspected});
}

math::Vec2 TextArea::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float padding = context.getMetric(Theme::Metric::ControlPaddingY) * 2.0F;
    const math::Vec2 size{std::min(constraints.getAvailableWidth(), 480.0F), Typography::getLineHeight(context, Theme::Font::Body) * static_cast<float>(rows) + padding};
    reportBaseline(TextEditor::getBaseline(context, size, {.input = {.keyboard = getKeyboard()}}));
    return size;
}

void TextArea::render(Context& context, const math::Rect&) {
    drawEntry(context, 0.0F, 0.0F, &scrolling);
}

// The scroll bar follows the pointer, so it paints as the highlight, which the field places over its text.
void TextArea::paintHighlight(PaintContext& paintContext, Painter& painter) {
    TextEditor::paintBar(painter, paintContext.getContext(), look);
}

} // namespace haylen::ui
