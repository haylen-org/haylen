#include "ui/components/inputs/TextArea.hpp"

#include <algorithm>

#include "haylen/ui/Context.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void TextArea::readMore(PropertyReader& reader) {
    reader.read("rows", Invalidation::kLayout | Invalidation::kAccessibility, rows, 1, 200);
    reader.read("scrollbar", Invalidation::kLayout, scrolling.barWanted);
}

math::Vec2 TextArea::measureContent(Context& context, float availableWidth) {
    const float padding = context.getMetric(Theme::Metric::ControlPaddingY) * 2.0F;
    return {std::min(availableWidth, 480.0F), Typography::getLineHeight(context, Theme::Font::Body) * static_cast<float>(rows) + padding};
}

void TextArea::render(Context& context, const math::Rect& bounds) {
    drawEntry(context, bounds, platform::TextInput::Keyboard::Multiline, 0.0F, 0.0F, &scrolling);
}

} // namespace haylen::ui
