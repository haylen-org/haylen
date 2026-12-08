#include "ui/components/inputs/TextArea.hpp"

#include <algorithm>

#include "haylen/ui/Context.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void TextArea::describe(KindBuilder<TextArea>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("TextArea").parts({"surface", "text", "placeholder", "scrollbar"}).event<TextEntry::Changed>().event<TextEntry::Submitted>();
    describeTextEntry(builder);
    builder.property<&TextArea::rows>("rows", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .minimum = 1, .maximum = 200, .flags = inspected});
    builder.property<&TextArea::scrolling, &TextEditor::Scrolling::barWanted>("scrollbar", {.invalidation = Invalidation::kLayout, .flags = inspected});
}

math::Vec2 TextArea::measureContent(Context& context, float availableWidth) {
    const float padding = context.getMetric(Theme::Metric::ControlPaddingY) * 2.0F;
    return {std::min(availableWidth, 480.0F), Typography::getLineHeight(context, Theme::Font::Body) * static_cast<float>(rows) + padding};
}

void TextArea::render(Context& context, const math::Rect& bounds) {
    drawEntry(context, bounds, platform::TextInput::Keyboard::Multiline, 0.0F, 0.0F, &scrolling);
}

} // namespace haylen::ui
